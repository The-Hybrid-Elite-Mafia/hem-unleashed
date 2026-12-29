// HEM Unleashed. GPL-3.0-or-later.
package com.hybridelitemafia.unleashed.soundtest

import android.Manifest
import android.annotation.SuppressLint
import android.app.Activity
import android.app.Notification
import android.app.NotificationChannel
import android.app.NotificationManager
import android.app.PendingIntent
import android.app.Service
import android.content.BroadcastReceiver
import android.content.Context
import android.content.Intent
import android.content.IntentFilter
import android.content.pm.PackageManager
import android.content.pm.ServiceInfo
import android.media.AudioAttributes
import android.media.AudioFormat
import android.media.AudioManager
import android.media.AudioPlaybackCaptureConfiguration
import android.media.AudioRecord
import android.media.AudioTimestamp
import android.media.AudioTrack
import android.media.audiofx.AudioEffect
import android.media.projection.MediaProjection
import android.media.projection.MediaProjectionManager
import android.os.Build
import android.os.Handler
import android.os.IBinder
import android.os.Looper
import android.os.Process
import java.nio.ByteBuffer
import java.nio.ByteOrder
import kotlin.concurrent.thread
import kotlin.math.abs
import kotlin.math.log10

enum class MuteWay { AUTO, SESSION, MIX, SWAP }

/** What the screen shows. Everything here is measured, nothing is assumed. */
object Live {
    @Volatile var running = false
    @Volatile var problem = ""
    @Volatile var target = ""
    @Volatile var device = ""
    @Volatile var inDb = -120f          // loudest sound taken from the app since the last look
    @Volatile var lastSoundAt = 0L      // when sound last arrived, uptime ms
    @Volatile var heardAnySound = false
    @Volatile var delayMs = Double.NaN
    @Volatile var worstDelayMs = 0.0
    @Volatile var engineMs = 0.0
    @Volatile var gaps = 0
    @Volatile var skips = 0
    @Volatile var mutedBy = ""          // right now; empty as soon as we stop
    @Volatile var wasMutedBy = ""       // in this run, kept for the results after Stop
    @Volatile var sessions = 0           // of the picked app, found so far
    @Volatile var specialPermission = false
    @Volatile var othersPlaying = false
    @Volatile var eqOn = true
    @Volatile var preset = 0            // Flat, so the first listen is a fair one
    @Volatile var wantDirect = true     // what the screen is set to
    @Volatile var direct = false        // what is running or ran last
    @Volatile var drop = 1              // how much of the preset's safety drop is kept: 0 all, 1 half, 2 none
    @Volatile var directOn = ""
    @Volatile var directWasOn = ""
    @Volatile var directOk = false      // the phone gave back the same curve we loaded
    @Volatile var directPoints = 0
    @Volatile var directDb = Float.NaN
    @Volatile var way = MuteWay.AUTO
}

class SoundService : Service() {
    private var projection: MediaProjection? = null
    private var worker: Thread? = null
    @Volatile private var alive = false
    private lateinit var muter: Muter
    private val main = Handler(Looper.getMainLooper())
    private val announced = HashMap<Int, String>()  // sessions that apps told everyone about
    private var targetUid = -1
    private var targetPackage = ""
    @Volatile private var swap = false
    private var ticks = 0

    private val sessionNews = object : BroadcastReceiver() {
        override fun onReceive(c: Context, i: Intent) {
            val id = i.getIntExtra(AudioEffect.EXTRA_AUDIO_SESSION, 0)
            val from = i.getStringExtra(AudioEffect.EXTRA_PACKAGE_NAME) ?: return
            if (i.action == AudioEffect.ACTION_OPEN_AUDIO_EFFECT_CONTROL_SESSION) announced[id] = from else announced.remove(id)
        }
    }

    override fun onBind(i: Intent?): IBinder? = null

    override fun onCreate() {
        super.onCreate()
        muter = Muter(this)
        val f = IntentFilter(AudioEffect.ACTION_OPEN_AUDIO_EFFECT_CONTROL_SESSION)
        f.addAction(AudioEffect.ACTION_CLOSE_AUDIO_EFFECT_CONTROL_SESSION)
        if (Build.VERSION.SDK_INT >= 33) registerReceiver(sessionNews, f, RECEIVER_EXPORTED)
        else @SuppressLint("UnspecifiedRegisterReceiverFlag") registerReceiver(sessionNews, f)
    }

    override fun onStartCommand(i: Intent?, flags: Int, id: Int): Int {
        if (i == null || i.action == STOP) {
            stopSelf()
            return START_NOT_STICKY
        }
        if (alive) return START_NOT_STICKY
        startForeground(1, notification(), ServiceInfo.FOREGROUND_SERVICE_TYPE_MEDIA_PROJECTION)
        targetUid = i.getIntExtra("uid", -1)
        targetPackage = i.getStringExtra("package") ?: ""
        Live.target = i.getStringExtra("label") ?: ""
        @Suppress("DEPRECATION") val consent = i.getParcelableExtra<Intent>("consent")
        val p = consent?.let { getSystemService(MediaProjectionManager::class.java).getMediaProjection(Activity.RESULT_OK, it) }
        if (p == null) return fail("The phone did not allow capture.")
        p.registerCallback(object : MediaProjection.Callback() {
            override fun onStop() = stopSelf()
        }, main)
        projection = p
        Live.apply {
            problem = ""; lastSoundAt = 0; heardAnySound = false; delayMs = Double.NaN; worstDelayMs = 0.0; gaps = 0; skips = 0; mutedBy = ""; wasMutedBy = ""
            running = true; direct = false
        }
        alive = true
        worker = thread(name = "sound") { soundLoop(p) }
        main.post(watch)
        return START_NOT_STICKY
    }

    private fun fail(why: String): Int {
        Live.problem = why
        stopSelf()
        return START_NOT_STICKY
    }

    /** Twice a second: find the app's sessions and keep the original silent. */
    private val watch = object : Runnable {
        override fun run() {
            if (!alive) return
            val special = checkSelfPermission(Manifest.permission.DUMP) == PackageManager.PERMISSION_GRANTED
            Live.specialPermission = special
            Live.othersPlaying = getSystemService(AudioManager::class.java).activePlaybackConfigurations.size > 1
            val known = announced.filterValues { it == targetPackage }.keys.toMutableSet()
            thread {
                if (special) Sessions.ask(targetUid)?.let { known += it }
                main.post { if (alive) mute(known) }
            }
            ++ticks
            main.postDelayed(this, 500)
        }
    }

    private fun mute(sessions: Set<Int>) {
        val way = Live.way
        Live.sessions = sessions.size
        // Never mute an app before its sound has reached us, or a blocked app would just go silent.
        val ready = Live.heardAnySound
        val held = muter.muteSessions(if (ready && (way == MuteWay.AUTO || way == MuteWay.SESSION)) sessions else emptySet())
        val noSession = ready && way == MuteWay.AUTO && !held && ticks > 4
        val speaker = muter.onSpeaker()
        val wantSwap = speaker && ready && (way == MuteWay.SWAP || noSession)
        if (swap && !wantSwap) {
            swap = false
            muter.release()
            if (held) muter.muteSessions(sessions)
        } else if (wantSwap && !swap) {
            swap = true
            muter.swapVolumes()
        } else if (swap) muter.holdSwap()
        val mix = muter.muteMix(ready && (way == MuteWay.MIX || (noSession && !speaker)))
        Live.mutedBy = if (held) "session ${muter.sessions.joinToString()}" else if (swap) "volume swap" else if (mix) "main output" else ""
        if (Live.mutedBy.isNotEmpty()) Live.wasMutedBy = Live.mutedBy
    }

    private fun makeTrack(onAlarm: Boolean): AudioTrack {
        val format = AudioFormat.Builder().setEncoding(AudioFormat.ENCODING_PCM_FLOAT).setSampleRate(RATE)
            .setChannelMask(AudioFormat.CHANNEL_OUT_STEREO).build()
        val smallest = AudioTrack.getMinBufferSize(RATE, AudioFormat.CHANNEL_OUT_STEREO, AudioFormat.ENCODING_PCM_FLOAT)
        val t = AudioTrack.Builder().setAudioFormat(format).setAudioAttributes(
            AudioAttributes.Builder().setUsage(if (onAlarm) AudioAttributes.USAGE_ALARM else AudioAttributes.USAGE_MEDIA)
                .setContentType(AudioAttributes.CONTENT_TYPE_MUSIC)
                .setAllowedCapturePolicy(AudioAttributes.ALLOW_CAPTURE_BY_NONE).build(),
        ).setPerformanceMode(AudioTrack.PERFORMANCE_MODE_LOW_LATENCY)
            .setBufferSizeInBytes(maxOf(smallest, BLOCK * 8 * 3)).build()
        if (onAlarm) t.preferredDevice = muter.musicDevice()
        t.play()
        return t
    }

    @SuppressLint("MissingPermission")  // the screen asks for it before starting us
    private fun soundLoop(p: MediaProjection) {
        Process.setThreadPriority(Process.THREAD_PRIORITY_URGENT_AUDIO)
        var record: AudioRecord? = null
        var track: AudioTrack? = null
        val engine = Native.create(RATE)
        try {
            val capture = AudioPlaybackCaptureConfiguration.Builder(p).addMatchingUid(targetUid)
                .addMatchingUsage(AudioAttributes.USAGE_MEDIA).addMatchingUsage(AudioAttributes.USAGE_GAME)
                .addMatchingUsage(AudioAttributes.USAGE_UNKNOWN).build()
            val format = AudioFormat.Builder().setEncoding(AudioFormat.ENCODING_PCM_FLOAT).setSampleRate(RATE)
                .setChannelMask(AudioFormat.CHANNEL_IN_STEREO).build()
            record = AudioRecord.Builder().setAudioFormat(format).setAudioPlaybackCaptureConfig(capture)
                .setBufferSizeInBytes(RATE / 5 * 8).build()
            var onAlarm = swap
            track = makeTrack(onAlarm)
            record.startRecording()

            val bytes = ByteBuffer.allocateDirect(BLOCK * 8).order(ByteOrder.nativeOrder())
            val floats = bytes.asFloatBuffer()
            val inTime = AudioTimestamp()
            val outTime = AudioTimestamp()
            var read = 0L
            var written = 0L
            var sinceMeasure = 0
            var settled = 0
            var eq: Boolean? = null
            var preset = -1
            var gapsBefore = 0
            var shortest = Double.MAX_VALUE
            val recent = DoubleArray(9)
            var recentAt = 0
            while (alive) {
                if (Live.eqOn != eq || Live.preset != preset) {
                    eq = Live.eqOn
                    preset = Live.preset
                    Native.set(engine, eq, preset)
                }
                if (swap != onAlarm) {
                    onAlarm = swap
                    gapsBefore += track!!.underrunCount
                    track.release()
                    track = makeTrack(onAlarm)
                    written = 0
                    settled = 0
                    recentAt = 0
                    shortest = Double.MAX_VALUE
                }
                bytes.clear()
                val got = record.read(bytes, BLOCK * 8, AudioRecord.READ_BLOCKING)
                if (got < 0) throw IllegalStateException("Capture stopped ($got).")
                val frames = got / 8
                read += frames
                var peak = 0f
                for (k in 0 until frames * 2) peak = maxOf(peak, abs(floats.get(k)))
                if (peak > 0) {
                    val db = 20 * log10(peak)
                    Live.inDb = maxOf(Live.inDb, db)
                    if (db > -80) {
                        Live.lastSoundAt = android.os.SystemClock.uptimeMillis()
                        Live.heardAnySound = true
                    }
                }
                Native.process(engine, bytes, frames)
                bytes.position(0).limit(frames * 8)
                val put = track!!.write(bytes, frames * 8, AudioTrack.WRITE_BLOCKING)
                if (put < 0) {  // the headphones changed: open the new output
                    track.release()
                    track = makeTrack(onAlarm)
                    written = 0
                    settled = 0
                    recentAt = 0
                    shortest = Double.MAX_VALUE
                    continue
                }
                written += put / 8
                Live.gaps = gapsBefore + track.underrunCount

                sinceMeasure += frames
                if (sinceMeasure < RATE / 10) continue
                sinceMeasure = 0
                Live.device = track.routedDevice?.productName?.toString() ?: ""
                val engineFrames = Native.latencyFrames(engine)
                Live.engineMs = engineFrames * 1000.0 / RATE
                // When was the last frame we read played by the app, and when will it reach the output?
                val inOk = record.getTimestamp(inTime, AudioTimestamp.TIMEBASE_MONOTONIC) == AudioRecord.SUCCESS
                val outOk = track.getTimestamp(outTime) && outTime.framePosition > 0
                if (inOk && outOk && ++settled > 4) {
                    val taken = inTime.nanoTime + (read - inTime.framePosition) * 1e9 / RATE
                    val heard = outTime.nanoTime + (written + engineFrames - outTime.framePosition) * 1e9 / RATE
                    // Single readings jump about, so show the middle one of the last nine.
                    recent[recentAt++ % recent.size] = (heard - taken) / 1e6
                    if (recentAt >= recent.size) {
                        Live.delayMs = recent.sorted()[recent.size / 2]
                        Live.worstDelayMs = maxOf(Live.worstDelayMs, Live.delayMs)
                    }
                }
                val m = Native.meters(engine, if (outOk) written - outTime.framePosition else 0)
                synchronized(meterLock) { meter = m }
                // The two clocks can drift apart. If the delay creeps up, jump over the surplus.
                if (recentAt >= recent.size) {
                    shortest = minOf(shortest, Live.delayMs)
                    val surplus = ((Live.delayMs - shortest) * RATE / 1000 / BLOCK).toInt()
                    if (surplus >= 4) {
                        repeat(surplus) {
                            bytes.clear()
                            read += maxOf(record.read(bytes, BLOCK * 8, AudioRecord.READ_BLOCKING), 0) / 8
                        }
                        ++Live.skips
                        recentAt = 0
                    }
                }
            }
        } catch (e: RuntimeException) {
            Live.problem = e.message ?: e.javaClass.simpleName
            main.post { stopSelf() }
        } finally {
            record?.release()
            track?.release()
            Native.destroy(engine)
        }
    }

    override fun onDestroy() {
        alive = false
        worker?.join(2000)
        main.removeCallbacks(watch)
        muter.release()
        projection?.stop()
        unregisterReceiver(sessionNews)
        Live.running = false
        Live.mutedBy = ""
        super.onDestroy()
    }

    private fun notification(): Notification {
        val n = getSystemService(NotificationManager::class.java)
        n.createNotificationChannel(NotificationChannel("run", "Running", NotificationManager.IMPORTANCE_LOW))
        val open = PendingIntent.getActivity(this, 0, Intent(this, MainActivity::class.java), PendingIntent.FLAG_IMMUTABLE)
        val stop = PendingIntent.getService(this, 1, Intent(this, SoundService::class.java).setAction(STOP), PendingIntent.FLAG_IMMUTABLE)
        return Notification.Builder(this, "run").setSmallIcon(R.drawable.icon).setContentTitle("Sound test is running")
            .setContentIntent(open).setOngoing(true).addAction(Notification.Action.Builder(null, "Stop", stop).build()).build()
    }

    companion object {
        const val RATE = 48000
        const val BLOCK = 480
        const val STOP = "stop"
        private val meterLock = Any()
        private var meter = floatArrayOf(-120f, -120f, 0f, 0f)
        fun meters(): FloatArray = synchronized(meterLock) { meter }
    }
}
