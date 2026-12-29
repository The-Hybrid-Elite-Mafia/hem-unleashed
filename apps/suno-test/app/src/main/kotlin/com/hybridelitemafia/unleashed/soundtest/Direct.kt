// HEM Unleashed. GPL-3.0-or-later.
package com.hybridelitemafia.unleashed.soundtest

import android.app.Notification
import android.app.NotificationChannel
import android.app.NotificationManager
import android.app.PendingIntent
import android.app.Service
import android.content.BroadcastReceiver
import android.content.Context
import android.content.Intent
import android.content.IntentFilter
import android.content.pm.ServiceInfo
import android.media.audiofx.AudioEffect
import android.media.audiofx.DynamicsProcessing
import android.media.audiofx.Visualizer
import android.os.Build
import android.os.Handler
import android.os.IBinder
import android.os.Looper
import kotlin.concurrent.thread
import kotlin.math.abs
import kotlin.math.pow

/**
 * The other way to equalize: nothing is captured or replayed. Our curve is loaded into the phone's own filter, sitting on the
 * picked app's sound if its session is known, otherwise on everything the phone plays. No second copy, so no echo.
 */
class DirectEq(session: Int) {
    /** How finely this phone lets us draw the curve. */
    val points: Int
    private val top: FloatArray
    private val fx: DynamicsProcessing

    init {
        var made: DynamicsProcessing? = null
        var edges = FloatArray(0)
        for (n in intArrayOf(96, 48, 31, 15)) {  // some phones refuse many points
            edges = FloatArray(n) { (20 * 1000.0.pow((it + 1.0) / n)).toFloat() }
            made = try { open(session, n) } catch (_: RuntimeException) { null }
            if (made != null) break
        }
        fx = made ?: throw IllegalStateException("This phone refuses an effect here.")
        top = edges
        points = edges.size
    }

    private fun open(session: Int, n: Int): DynamicsProcessing {
        val c = DynamicsProcessing.Config.Builder(DynamicsProcessing.VARIANT_FAVOR_FREQUENCY_RESOLUTION, 2, true, n, false, 0, false, 0, true)
            .setPreferredFrameDuration(40f).build()
        val e = DynamicsProcessing(PRIORITY, session, c)
        if (!e.hasControl()) { e.release(); throw IllegalStateException("Another app holds it.") }
        return e
    }

    /** True if the phone really took every point; read back, not assumed. */
    fun load(preset: Int, drop: Int): Boolean {
        // Each point holds from the last edge up to its own, so ask for the curve in the middle.
        val middle = FloatArray(points) { kotlin.math.sqrt((if (it == 0) 20f else top[it - 1]) * top[it]) }
        val v = Native.curve(preset, middle)
        // Presets come down first so a boost has room. Keeping less of that is louder, and the limiter catches the peaks.
        if (v[0] < 0) v[0] *= 1 - drop / 2f
        val eq = DynamicsProcessing.Eq(true, true, points)
        for (i in 0 until points) eq.setBand(i, DynamicsProcessing.EqBand(true, top[i], v[i + 1]))
        fx.setPreEqAllChannelsTo(eq)
        fx.setInputGainAllChannelsTo(v[0])
        fx.setLimiterAllChannelsTo(DynamicsProcessing.Limiter(true, true, 0, 1f, 60f, 20f, -0.5f, 0f))
        return abs(fx.getInputGainByChannelIndex(0) - v[0]) < .1f &&
            (0 until points).all { abs(fx.getPreEqBandByChannelIndex(0, it).gain - v[it + 1]) < .1f }
    }

    fun power(on: Boolean) { if (fx.enabled != on) fx.enabled = on }
    fun held() = fx.hasControl()
    fun release() = fx.release()

    companion object { private const val PRIORITY = 1000 }
}

class DirectService : Service() {
    private val main = Handler(Looper.getMainLooper())
    private val announced = HashMap<Int, String>()
    private val on = HashMap<Int, DirectEq>()
    private var uid = -1
    private var pkg = ""
    private var preset = -1
    private var drop = -1
    private var alive = false
    private var meter: Visualizer? = null

    private val news = object : BroadcastReceiver() {
        override fun onReceive(c: Context, i: Intent) {
            val id = i.getIntExtra(AudioEffect.EXTRA_AUDIO_SESSION, 0)
            val from = i.getStringExtra(AudioEffect.EXTRA_PACKAGE_NAME) ?: return
            if (i.action == AudioEffect.ACTION_OPEN_AUDIO_EFFECT_CONTROL_SESSION) announced[id] = from else announced.remove(id)
        }
    }

    override fun onBind(i: Intent?): IBinder? = null
    override fun onCreate() {
        super.onCreate()
        val f = IntentFilter(AudioEffect.ACTION_OPEN_AUDIO_EFFECT_CONTROL_SESSION)
        f.addAction(AudioEffect.ACTION_CLOSE_AUDIO_EFFECT_CONTROL_SESSION)
        if (Build.VERSION.SDK_INT >= 33) registerReceiver(news, f, RECEIVER_EXPORTED)
        else @android.annotation.SuppressLint("UnspecifiedRegisterReceiverFlag") registerReceiver(news, f)
    }

    override fun onStartCommand(i: Intent?, flags: Int, id: Int): Int {
        if (i == null || i.action == SoundService.STOP) { stopSelf(); return START_NOT_STICKY }
        if (alive) return START_NOT_STICKY
        startForeground(2, notification(), ServiceInfo.FOREGROUND_SERVICE_TYPE_MEDIA_PLAYBACK)
        uid = i.getIntExtra("uid", -1)
        pkg = i.getStringExtra("package") ?: ""
        Live.apply { target = i.getStringExtra("label") ?: ""; problem = ""; directOn = ""; directWasOn = ""; directOk = false; directDb = Float.NaN; running = true; direct = true }
        alive = true
        main.post(watch)
        return START_NOT_STICKY
    }

    private val watch = object : Runnable {
        override fun run() {
            if (!alive) return
            val special = Helper.given(this@DirectService)
            Live.specialPermission = special
            val known = announced.filterValues { it == pkg }.keys.toMutableSet()
            thread {
                if (special) Sessions.ask(uid)?.let { known += it }
                main.post { if (alive) attach(known) }
            }
            main.postDelayed(this, 500)
        }
    }

    private fun attach(found: Set<Int>) {
        Live.sessions = found.size
        val want = if (found.isEmpty()) setOf(0) else found  // 0 is everything the phone plays
        (on.keys - want).toList().forEach { on.remove(it)?.release() }
        var fresh = preset != Live.preset || drop != Live.drop
        preset = Live.preset
        drop = Live.drop
        try {
            for (id in want) {
                if (on[id]?.held() == false) on.remove(id)?.release()
                if (id !in on) { on[id] = DirectEq(id); fresh = true }
            }
            if (fresh) Live.directOk = on.values.map { it.load(preset, drop) }.all { it }
            on.values.forEach { it.power(Live.eqOn) }
            Live.problem = ""
        } catch (e: RuntimeException) {
            Live.problem = "This phone does not let us do it directly (${e.message})."
        }
        Live.directPoints = on.values.minOfOrNull { it.points } ?: 0
        Live.directOn = if (on.isEmpty()) "" else if (0 in on) "everything the phone plays" else "only ${Live.target}"
        if (Live.directOn.isNotEmpty()) Live.directWasOn = Live.directOn
        measure()
    }

    /** The phone's own reading of what it is playing. On the whole-phone effect it reads before our curve, so it is not shown then. */
    private fun measure() = if (0 in on || on.isEmpty()) Live.directDb = Float.NaN else try {
        val v = meter ?: Visualizer(0).also { it.measurementMode = Visualizer.MEASUREMENT_MODE_PEAK_RMS; it.enabled = true; meter = it }
        val m = Visualizer.MeasurementPeakRms()
        Live.directDb = if (v.getMeasurementPeakRms(m) == Visualizer.SUCCESS) m.mRms / 100f else Float.NaN
    } catch (_: RuntimeException) {
        Live.directDb = Float.NaN
    }

    override fun onDestroy() {
        alive = false
        main.removeCallbacks(watch)
        on.values.forEach { it.release() }
        on.clear()
        meter?.release()
        unregisterReceiver(news)
        if (Live.direct) Live.running = false
        Live.directOn = ""
        super.onDestroy()
    }

    private fun notification(): Notification {
        val n = getSystemService(NotificationManager::class.java)
        n.createNotificationChannel(NotificationChannel("run", "Running", NotificationManager.IMPORTANCE_LOW))
        val open = PendingIntent.getActivity(this, 0, Intent(this, MainActivity::class.java), PendingIntent.FLAG_IMMUTABLE)
        val stop = PendingIntent.getService(this, 2, Intent(this, DirectService::class.java).setAction(SoundService.STOP), PendingIntent.FLAG_IMMUTABLE)
        return Notification.Builder(this, "run").setSmallIcon(R.drawable.icon).setContentTitle("Sound test is running")
            .setContentIntent(open).setOngoing(true).addAction(Notification.Action.Builder(null, "Stop", stop).build()).build()
    }
}
