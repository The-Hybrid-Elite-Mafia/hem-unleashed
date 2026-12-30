// HEM Unleashed. Copyright (C) 2026 Hybrid Elite Mafia. GPL-3.0-or-later.
package com.hybridelitemafia.unleashed.equalizer

import android.app.*
import android.content.*
import android.content.pm.ServiceInfo
import android.media.*
import android.media.audiofx.AudioEffect
import android.os.*
import android.service.quicksettings.*
import android.view.KeyEvent
import kotlin.concurrent.thread

/** Which app plays through which sound session, read from the phone's own list. Needs the one-time permission. */
object Sessions {
    private val line = Regex("""u/pid:(\d+)/\d+ state:(\w+).*?sessionId:(\d+)""")
    class Playing(val uid: Int, val session: Int, val sounding: Boolean)

    fun parse(report: String) = report.lineSequence().filter { "AudioPlaybackConfiguration" in it }.mapNotNull { line.find(it) }
        .filter { it.groupValues[2] != "released" && it.groupValues[3].toInt() > 0 }
        .map { Playing(it.groupValues[1].toInt(), it.groupValues[3].toInt(), it.groupValues[2] == "started") }.toList()

    /** Background thread. Null when the phone says no. */
    fun ask(): List<Playing>? = try {
        val p = ProcessBuilder("/system/bin/dumpsys", "audio").redirectErrorStream(true).start()
        val text = p.inputStream.bufferedReader().use { it.readText() }
        p.waitFor()
        if ("AudioPlaybackConfiguration" in text || "players" in text) parse(text) else null
    } catch (_: java.io.IOException) { null }
}

/** Keeps our curve on the phone's sound while the app is closed. */
class EqService : Service() {
    private val main = Handler(Looper.getMainLooper())
    /** Everything that talks to the phone's filter happens here, one thing at a time. */
    private val worker = HandlerThread("equalizer").apply { start() }
    private val work = Handler(worker.looper)
    private lateinit var audio: AudioManager
    private val announced = HashMap<Int, String>()   // main thread
    private var listed: List<Sessions.Playing> = emptyList()
    private val on = HashMap<Int, DirectEq>()        // worker thread
    private var onDetail: Detail? = null
    @Volatile private var alive = false
    private var asking = false
    private var askAgain = false
    private var volumeWas = -1
    private var pausedByUs = false
    private var firstDevices = true

    private val news = object : BroadcastReceiver() {
        override fun onReceive(c: Context, i: Intent) {
            when (i.action) {
                AudioEffect.ACTION_OPEN_AUDIO_EFFECT_CONTROL_SESSION -> {
                    val from = i.getStringExtra(AudioEffect.EXTRA_PACKAGE_NAME) ?: return
                    val id = i.getIntExtra(AudioEffect.EXTRA_AUDIO_SESSION, 0)
                    if (id <= 0) return
                    announced[id] = from
                    seen(from)
                }
                AudioEffect.ACTION_CLOSE_AUDIO_EFFECT_CONTROL_SESSION -> announced.remove(i.getIntExtra(AudioEffect.EXTRA_AUDIO_SESSION, 0))
                VOLUME -> volume()
            }
            look()
        }
    }
    private val playback = object : AudioManager.AudioPlaybackCallback() {
        override fun onPlaybackConfigChanged(configs: MutableList<AudioPlaybackConfiguration>) = look()
    }
    private val devices = object : AudioDeviceCallback() {
        override fun onAudioDevicesAdded(added: Array<out AudioDeviceInfo>) {
            val was = firstDevices  // the phone starts by telling what was there all along
            firstDevices = false
            device()
            if (was) return
            val s = Store.saved
            val kinds = added.filter { it.isSink }.map { kind(it) }
            if (s.resumeWired && (Kind.Wired in kinds || Kind.Usb in kinds) || s.resumeBluetooth && Kind.Bluetooth in kinds)
                main.postDelayed({ if (alive && !audio.isMusicActive) key(KeyEvent.KEYCODE_MEDIA_PLAY) }, 1500)
        }
        override fun onAudioDevicesRemoved(removed: Array<out AudioDeviceInfo>) = device()
    }
    private val changed: () -> Unit = { apply(); notice() }
    /** Players that come and go are heard about at once; this only notices when another app takes the sound away from us. */
    private val check = object : Runnable { override fun run() { if (alive) { look(); main.postDelayed(this, 4000) } } }

    override fun onBind(i: Intent?): IBinder? = null

    @android.annotation.SuppressLint("UnspecifiedRegisterReceiverFlag")
    override fun onCreate() {
        super.onCreate()
        Store.start(this)
        audio = getSystemService(AudioManager::class.java)
        val f = IntentFilter(AudioEffect.ACTION_OPEN_AUDIO_EFFECT_CONTROL_SESSION)
        f.addAction(AudioEffect.ACTION_CLOSE_AUDIO_EFFECT_CONTROL_SESSION)
        f.addAction(VOLUME)
        if (Build.VERSION.SDK_INT >= 33) registerReceiver(news, f, RECEIVER_EXPORTED) else registerReceiver(news, f)
    }

    override fun onStartCommand(i: Intent?, flags: Int, id: Int): Int {
        if (Build.VERSION.SDK_INT >= 34) startForeground(1, notification(), ServiceInfo.FOREGROUND_SERVICE_TYPE_SPECIAL_USE) else startForeground(1, notification())
        when (i?.action) {
            FLIP -> Store.change { it.copy(on = !it.on) }
            CLOSE -> { quit(this); return START_NOT_STICKY }
        }
        if (!alive) {
            alive = true
            Store.live { it.copy(running = true) }
            Store.listeners += changed
            audio.registerAudioPlaybackCallback(playback, main)
            audio.registerAudioDeviceCallback(devices, main)
            volume()
            device()
            main.post(check)
        }
        return START_STICKY
    }

    // ---- where the sound goes
    private fun device() {
        val all = if (Build.VERSION.SDK_INT >= 33) audio.getAudioDevicesForAttributes(AudioAttributes.Builder().setUsage(AudioAttributes.USAGE_MEDIA).build())
            else audio.getDevices(AudioManager.GET_DEVICES_OUTPUTS).toList()
        // Older phones only list what is there; music goes to the first of these that is.
        val d = listOf(Kind.Bluetooth, Kind.Usb, Kind.Wired, Kind.Cast, Kind.Speaker, Kind.Other).firstNotNullOfOrNull { k -> all.firstOrNull { kind(it) == k } } ?: return
        val k = kind(d)
        val name = if (k == Kind.Speaker) "Phone speaker" else d.productName?.toString()?.ifEmpty { null } ?: k.title.replaceFirstChar { it.uppercase() }
        type = d.type
        val fresh = Store.now.kind != k || Store.now.device != name
        Store.live { it.copy(kind = k, device = name, rate = audio.getProperty(AudioManager.PROPERTY_OUTPUT_SAMPLE_RATE)?.toIntOrNull() ?: 0) }
        volume()
        if (fresh) {
            val s = Store.saved
            (s.forDevice["${k.name} $name"] ?: s.forKind[k])?.let { if (it != s.preset || s.changed) Store.load(it) }
        }
        look()
    }
    private var type = AudioDeviceInfo.TYPE_BUILTIN_SPEAKER

    private fun volume() {
        val v = audio.getStreamVolume(AudioManager.STREAM_MUSIC)
        val s = Store.saved
        if (s.pauseAtZero && volumeWas >= 0) {
            if (v == 0 && volumeWas > 0 && audio.isMusicActive) { key(KeyEvent.KEYCODE_MEDIA_PAUSE); pausedByUs = true }
            else if (v > 0 && volumeWas == 0 && pausedByUs) { key(KeyEvent.KEYCODE_MEDIA_PLAY); pausedByUs = false }
        }
        volumeWas = v
        val under = try { -audio.getStreamVolumeDb(AudioManager.STREAM_MUSIC, v, type).toDouble() } catch (_: RuntimeException) { 0.0 }
        Store.live { it.copy(volume = v, volumeMost = audio.getStreamMaxVolume(AudioManager.STREAM_MUSIC), spareDb = if (under.isNaN()) 0.0 else under.coerceIn(0.0, 60.0)) }
        apply()
    }
    private fun key(code: Int) { for (a in intArrayOf(KeyEvent.ACTION_DOWN, KeyEvent.ACTION_UP)) audio.dispatchMediaKeyEvent(KeyEvent(a, code)) }

    // ---- what is playing
    private fun seen(pkg: String) {
        if (pkg == packageName) return
        Store.change { s ->
            val old = s.apps[pkg]
            val t = System.currentTimeMillis()
            if (old != null && t - old.seen < 60_000) s else s.copy(apps = s.apps + (pkg to (old ?: AppChoice(label(this, pkg))).copy(seen = t)))
        }
    }

    private fun look() {
        if (!alive) return
        if (asking) { askAgain = true; return }
        val may = Helper.given(this)
        if (!may) { listed = emptyList(); Store.live { it.copy(permission = false) }; return apply() }
        asking = true
        thread(name = "sessions") {
            val found = Sessions.ask()
            main.post {
                asking = false
                listed = found ?: emptyList()
                Store.live { it.copy(permission = true) }
                for (p in listed) if (p.sounding) packages(p.uid).firstOrNull()?.let(::seen)
                apply()
                if (askAgain) { askAgain = false; look() }
            }
        }
    }
    private fun packages(uid: Int) = packageManager.getPackagesForUid(uid)?.filter { it != packageName && !it.startsWith("com.android.systemui") } ?: emptyList()

    /** Works out which sound goes on which session, and hands it to the worker. Only the newest counts. */
    private fun apply() {
        if (!alive) return
        val s = Store.saved
        val spare = if (if (Store.now.kind == Kind.Bluetooth) s.spareBluetooth else s.spare) Store.now.spareDb else 0.0
        val want = HashMap<Int, Shape>()
        val names = LinkedHashSet<String>()
        val music = audio.isMusicActive
        if (s.on) {
            if (s.everything) want[0] = s.shape(null, spare)
            else {
                val sounding = listed.filter { it.sounding }.map { it.session }.toSet()
                val who = HashMap<Int, String>(announced)
                for (p in listed) packages(p.uid).let { all -> all.firstOrNull { it in s.apps } ?: all.firstOrNull() }?.let { who[p.session] = it }
                for ((id, pkg) in who) {
                    val a = s.apps[pkg] ?: continue
                    if (!a.on) continue
                    want[id] = s.shape(a, spare)
                    if (if (Store.now.permission) id in sounding else music) names += a.name
                }
            }
        }
        work.removeCallbacksAndMessages(null)
        work.post { load(want, s.detail, names.toList(), music) }
    }

    private fun load(want: Map<Int, Shape>, detail: Detail, names: List<String>, music: Boolean) {
        if (detail != onDetail) { on.values.forEach { it.release() }; on.clear(); onDetail = detail }
        (on.keys - want.keys).toList().forEach { on.remove(it)?.release() }
        var problem = ""
        var took = true
        for ((id, x) in want) try {
            if (on[id]?.held() == false) on.remove(id)?.release()
            val e = on.getOrPut(id) { DirectEq(id, detail) }
            took = e.load(x) && took
            e.power(true)
        } catch (e: RuntimeException) {
            on.remove(id)?.release()
            problem = e.message ?: "This phone refuses it."
        }
        val points = on.values.minOfOrNull { it.points } ?: 0
        val count = on.size
        main.post { if (alive) Store.live { it.copy(playing = music, apps = names, attached = count > 0, taken = took && count > 0, points = points, sessions = count, problem = problem) } }
    }

    override fun onDestroy() {
        alive = false
        main.removeCallbacksAndMessages(null)
        Store.listeners -= changed
        unregisterReceiver(news)
        audio.unregisterAudioPlaybackCallback(playback)
        audio.unregisterAudioDeviceCallback(devices)
        work.removeCallbacksAndMessages(null)
        work.post { on.values.forEach { it.release() }; on.clear() }
        worker.quitSafely()
        Store.live { Now(volume = it.volume, volumeMost = it.volumeMost, permission = it.permission) }
        Store.flush()
        super.onDestroy()
    }

    // ---- the notification and the button in the pull-down shade
    private var shownOn: Pair<Boolean, String>? = null
    private fun notice() {
        val s = Store.saved
        if (!alive || shownOn == s.on to s.preset) return
        getSystemService(NotificationManager::class.java).notify(1, notification())
        TileService.requestListeningState(this, ComponentName(this, EqTile::class.java))
    }
    private fun notification(): Notification {
        val s = Store.saved
        shownOn = s.on to s.preset
        getSystemService(NotificationManager::class.java).createNotificationChannel(NotificationChannel("run", "Equalizer is on", NotificationManager.IMPORTANCE_LOW).apply { setShowBadge(false) })
        val open = PendingIntent.getActivity(this, 0, Intent(this, MainActivity::class.java), PendingIntent.FLAG_IMMUTABLE)
        fun act(code: Int, what: String) = PendingIntent.getService(this, code, Intent(this, EqService::class.java).setAction(what), PendingIntent.FLAG_IMMUTABLE)
        return Notification.Builder(this, "run").setSmallIcon(R.drawable.ic_eq).setContentTitle(if (s.on) "Equalizer is on" else "Equalizer is off").setContentText(s.preset.ifEmpty { null })
            .setContentIntent(open).setOngoing(true).setShowWhen(false)
            .addAction(Notification.Action.Builder(null, if (s.on) "Turn off" else "Turn on", act(1, FLIP)).build())
            .addAction(Notification.Action.Builder(null, "Close", act(2, CLOSE)).build()).build()
    }

    companion object {
        const val FLIP = "flip"
        const val CLOSE = "close"
        private const val VOLUME = "android.media.VOLUME_CHANGED_ACTION"
        fun run(c: Context, action: String? = null) = c.startForegroundService(Intent(c, EqService::class.java).setAction(action))
        /** All the way closed: off the sound, out of the notifications, and off the list of open apps. It stays closed until it is opened again. */
        fun quit(c: Context) {
            c.stopService(Intent(c, EqService::class.java))
            c.getSystemService(ActivityManager::class.java).appTasks.forEach { it.finishAndRemoveTask() }
        }
        fun label(c: Context, pkg: String): String = try { c.packageManager.run { getApplicationLabel(getApplicationInfo(pkg, 0)).toString() } } catch (_: android.content.pm.PackageManager.NameNotFoundException) { pkg }
        fun kind(d: AudioDeviceInfo) = when (d.type) {
            AudioDeviceInfo.TYPE_WIRED_HEADPHONES, AudioDeviceInfo.TYPE_WIRED_HEADSET, AudioDeviceInfo.TYPE_LINE_ANALOG -> Kind.Wired
            AudioDeviceInfo.TYPE_BUILTIN_SPEAKER -> Kind.Speaker
            AudioDeviceInfo.TYPE_BLUETOOTH_A2DP, 26, 27, 30 -> Kind.Bluetooth  // the last three: Bluetooth LE headset, speaker, broadcast
            AudioDeviceInfo.TYPE_USB_DEVICE, AudioDeviceInfo.TYPE_USB_HEADSET, AudioDeviceInfo.TYPE_USB_ACCESSORY -> Kind.Usb
            else -> Kind.Other
        }
    }
}

/** Starts again after the phone restarts or the app is updated. */
class BootReceiver : BroadcastReceiver() {
    override fun onReceive(c: Context, i: Intent) {
        if (i.action != Intent.ACTION_BOOT_COMPLETED && i.action != Intent.ACTION_MY_PACKAGE_REPLACED) return
        Store.start(c)
        if (Store.saved.boot) EqService.run(c)
    }
}

/** The on and off button in the pull-down shade. */
class EqTile : TileService() {
    override fun onStartListening() { Store.start(this); show() }
    override fun onClick() {
        Store.change { it.copy(on = if (Store.now.running) !it.on else true) }
        EqService.run(this)
        show()
    }
    private fun show() = qsTile?.run {
        state = if (Store.saved.on) Tile.STATE_ACTIVE else Tile.STATE_INACTIVE
        label = "HEM EQ"
        if (Build.VERSION.SDK_INT >= 29) subtitle = Store.saved.preset
        updateTile()
    }
}
