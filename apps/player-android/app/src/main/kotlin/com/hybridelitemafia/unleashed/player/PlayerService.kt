// HEM Unleashed. Copyright (C) 2026 Hybrid Elite Mafia. GPL-3.0-or-later.
package com.hybridelitemafia.unleashed.player

import android.app.*
import android.content.*
import android.content.pm.PackageManager
import android.content.pm.ServiceInfo
import android.media.MediaDescription
import android.media.browse.MediaBrowser
import android.service.media.MediaBrowserService
import android.graphics.Bitmap
import android.graphics.drawable.Icon
import android.media.AudioAttributes
import android.media.AudioFocusRequest
import android.media.AudioManager
import android.media.MediaMetadata
import android.media.ToneGenerator
import android.media.audiofx.AudioEffect
import android.media.session.MediaSession
import android.media.session.PlaybackState
import android.os.*
import android.view.KeyEvent
import kotlinx.coroutines.launch

/** Keeps the music going when the screen is off, and answers the lock screen, headphone buttons and other apps. */
class PlayerService : MediaBrowserService() {
    private lateinit var session: MediaSession
    private lateinit var audio: AudioManager
    private lateinit var focus: AudioFocusRequest
    private lateinit var wake: PowerManager.WakeLock
    private var hasFocus = false
    private var resumeAfter = false
    private var foreground = false
    private var picture: Pair<Long, Bitmap?> = 0L to null
    private var shown = "" // what the lock screen was last told

    private val unplugged = object : BroadcastReceiver() {
        override fun onReceive(c: Context, i: Intent) { if (i.action == AudioManager.ACTION_AUDIO_BECOMING_NOISY && !Dac.ours() && Core.on("phone.unplug")) { resumeAfter = false; Core.pause() } }
    }

    override fun onCreate() {
        super.onCreate()
        running = this
        Trouble.watch(this)
        Core.start(this)
        audio = getSystemService(AudioManager::class.java)
        wake = getSystemService(PowerManager::class.java).newWakeLock(PowerManager.PARTIAL_WAKE_LOCK, "hem:music")
        wake.setReferenceCounted(false)
        focus = AudioFocusRequest.Builder(AudioManager.AUDIOFOCUS_GAIN)
            .setAudioAttributes(AudioAttributes.Builder().setUsage(AudioAttributes.USAGE_MEDIA).setContentType(AudioAttributes.CONTENT_TYPE_MUSIC).build())
            .setWillPauseWhenDucked(true) // the listener chooses what happens then
            .setOnAudioFocusChangeListener(::focusChanged, Handler(Looper.getMainLooper())).build()
        getSystemService(NotificationManager::class.java).createNotificationChannel(
            NotificationChannel(CHANNEL, "Player", NotificationManager.IMPORTANCE_LOW).apply { description = "The song that is playing, with buttons"; setShowBadge(false) })
        session = MediaSession(this, "HEM Unleashed").apply {
            setCallback(object : MediaSession.Callback() {
                override fun onPlay() = run { Core.play(); Unit }
                override fun onPause() = run { resumeAfter = false; Core.pause(); Unit }
                override fun onStop() = run { Core.pause(); Unit }
                override fun onSkipToNext() = run { Core.next(); Unit }
                override fun onSkipToPrevious() = run { Core.previous(); Unit }
                override fun onSeekTo(pos: Long) = run { Core.seek(pos); Unit }
                override fun onFastForward() = run { Core.skip(10_000); Unit }
                override fun onRewind() = run { Core.skip(-10_000); Unit }
                override fun onPlayFromMediaId(id: String, extras: Bundle?) = chosen(id)
                override fun onPlayFromSearch(query: String?, extras: Bundle?) = Core.playWords(query ?: "")
                override fun onCustomAction(action: String, extras: Bundle?) = extra(action.toInt())
                override fun onMediaButtonEvent(i: Intent): Boolean {
                    @Suppress("DEPRECATION") val k = i.getParcelableExtra<KeyEvent>(Intent.EXTRA_KEY_EVENT)
                    val first = k?.action == KeyEvent.ACTION_DOWN && k.repeatCount == 0
                    val deaf = when {
                        !Core.on("phone.buttons") -> "not answered, the setting is off"
                        Core.device.kind == 2 && SystemClock.elapsedRealtime() - Core.bluetoothAt < Core.num("phone.calm") * 1000L -> "not answered, Bluetooth had just connected"
                        else -> null
                    }
                    if (deaf != null) { if (first) Buttons.add(k!!.keyCode, deaf); return true }
                    if (first && Core.on("phone.beep")) beep()
                    if (pressed(i)) return true
                    if (k?.action == KeyEvent.ACTION_DOWN && k.repeatCount == 0) Buttons.add(k.keyCode, "done as it says")
                    return super.onMediaButtonEvent(i)
                }
            })
            setSessionActivity(PendingIntent.getActivity(this@PlayerService, 0, Core.open(this@PlayerService), PendingIntent.FLAG_IMMUTABLE))
            isActive = true
        }
        sessionToken = session.sessionToken
        registerReceiver(unplugged, IntentFilter(AudioManager.ACTION_AUDIO_BECOMING_NOISY))
        if (Build.VERSION.SDK_INT >= 33) registerReceiver(asked, IntentFilter(WHO), RECEIVER_EXPORTED) else @Suppress("UnspecifiedRegisterReceiverFlag") registerReceiver(asked, IntentFilter(WHO))
        contentResolver.registerContentObserver(android.provider.Settings.System.CONTENT_URI, true, silence)
        Core.watchers += ::update
    }

    override fun onStartCommand(i: Intent?, flags: Int, id: Int): Int {
        front() // the system wants this at once, whatever the button says
        started = true
        when (i?.action) {
            "toggle" -> Core.playPause()
            "next" -> Core.next()
            "extra" -> extra(i.getIntExtra("n", 0))
            "previous" -> Core.previous()
            "nextList" -> Core.nextList()
            "previousList" -> Core.previousList()
            "close" -> { close(); return START_NOT_STICKY }
        }
        update()
        return START_NOT_STICKY
    }

    private fun beep() { try { val t = ToneGenerator(AudioManager.STREAM_MUSIC, 60); t.startTone(ToneGenerator.TONE_PROP_BEEP, 80); hand.postDelayed({ t.release() }, 400) } catch (_: RuntimeException) { /* the phone has no free tone right now */ } }
    private val silence = object : android.database.ContentObserver(Handler(Looper.getMainLooper())) {
        override fun onChange(self: Boolean) { if (Core.now.sounding && Core.on("phone.zero") && Volume.now(this@PlayerService) == 0f) Core.pause() }
    }

    // A separate equalizer is told which sound is ours, and may ask when it starts after us.
    private var told = 0
    private val asked = object : BroadcastReceiver() { override fun onReceive(c: Context, i: Intent) { tellSession(0); if (Core.now.sounding) announce() } }
    private fun announce() { if (Core.ready) tellSession(Native.ask(Do.Session, Pack().i(0)).i()) }
    private fun tellSession(id: Int) {
        if (id == told) return
        fun say(what: String, n: Int) = sendBroadcast(Intent(what).putExtra(AudioEffect.EXTRA_AUDIO_SESSION, n).putExtra(AudioEffect.EXTRA_PACKAGE_NAME, packageName).putExtra(AudioEffect.EXTRA_CONTENT_TYPE, AudioEffect.CONTENT_TYPE_MUSIC))
        if (told != 0) say(AudioEffect.ACTION_CLOSE_AUDIO_EFFECT_CONTROL_SESSION, told)
        if (id != 0) say(AudioEffect.ACTION_OPEN_AUDIO_EFFECT_CONTROL_SESSION, id)
        told = id
    }

    private fun close() = Core.quit(this)
    private fun finish() { foreground = false; stopForeground(STOP_FOREGROUND_REMOVE); getSystemService(NotificationManager::class.java).cancel(1); started = false; stopSelf() }
    private fun extra(n: Int) { if (n == 1) close() else Core.extra(n) }

    // One button on a headphone wire does three things: count the presses, then act.
    private val hand = Handler(Looper.getMainLooper())
    private var presses = 0
    private val counted = Runnable { when (presses) { 1 -> Core.playPause(); 2 -> Core.next(); else -> Core.previous() }
        Buttons.add(KeyEvent.KEYCODE_HEADSETHOOK, when (presses) { 1 -> "one press, play or pause"; 2 -> "two presses, next song"; else -> "three presses, previous song" }); presses = 0 }
    private fun pressed(i: Intent): Boolean {
        @Suppress("DEPRECATION") val k = i.getParcelableExtra<KeyEvent>(Intent.EXTRA_KEY_EVENT) ?: return false
        if (k.keyCode != KeyEvent.KEYCODE_HEADSETHOOK && k.keyCode != KeyEvent.KEYCODE_MEDIA_PLAY_PAUSE || !Core.on("phone.presses")) return false
        if (k.action != KeyEvent.ACTION_DOWN || k.repeatCount > 0) return true
        presses++
        hand.removeCallbacks(counted)
        hand.postDelayed(counted, if (presses > 2) 0 else 350)
        return true
    }

    private fun focusChanged(change: Int) {
        when (change) {
            AudioManager.AUDIOFOCUS_GAIN -> { hasFocus = true; Core.duck(1f); if (resumeAfter) { resumeAfter = false; Core.play() } }
            AudioManager.AUDIOFOCUS_LOSS -> { hasFocus = false; resumeAfter = false; Core.pause() }
            AudioManager.AUDIOFOCUS_LOSS_TRANSIENT -> { hasFocus = false; resumeAfter = Core.now.sounding && Core.num("phone.back") == 1; Core.pause() }
            AudioManager.AUDIOFOCUS_LOSS_TRANSIENT_CAN_DUCK -> when (Core.num("phone.short")) {
                0 -> Core.duck(Core.num("phone.low") / 100f)
                1 -> { resumeAfter = Core.now.sounding; Core.pause() } // the focus stays ours, and comes back as a gain
            }
        }
    }

    private var turned: Dac.Held? = null // the DAC the volume keys turn
    private fun update() {
        val n = Core.now
        val d = Dac.now
        if (d !== turned) {
            turned = d
            if (d != null) session.setPlaybackToRemote(Dac.volume(applicationContext, d))
            else session.setPlaybackToLocal(AudioAttributes.Builder().setUsage(AudioAttributes.USAGE_MEDIA).build())
        }
        val s = Core.song
        if (n.play == Play.Playing) announce()
        if (n.sounding) {
            if (!wake.isHeld) wake.acquire(12 * 3600_000L)
            if (!Core.on("phone.focus")) { if (hasFocus) { audio.abandonAudioFocusRequest(focus); hasFocus = false } }
            else if (!hasFocus) {
                hasFocus = audio.requestAudioFocus(focus) == AudioManager.AUDIOFOCUS_REQUEST_GRANTED
                if (!hasFocus) { Core.message = "The phone is using the sound for a call right now"; Core.pause() }
            }
        } else if (wake.isHeld) wake.release()

        val live = n.lengthMs <= 0
        val extras = extras()
        session.setPlaybackState(PlaybackState.Builder()
            .setState(when (n.play) { Play.Playing -> PlaybackState.STATE_PLAYING; Play.Loading -> PlaybackState.STATE_BUFFERING; Play.Paused -> PlaybackState.STATE_PAUSED; Play.Stopped -> PlaybackState.STATE_STOPPED },
                n.positionMs, if (n.play == Play.Playing) 1f else 0f, n.at)
            .setActions(PlaybackState.ACTION_PLAY or PlaybackState.ACTION_PAUSE or PlaybackState.ACTION_PLAY_PAUSE or PlaybackState.ACTION_STOP or PlaybackState.ACTION_SKIP_TO_NEXT or
                PlaybackState.ACTION_SKIP_TO_PREVIOUS or PlaybackState.ACTION_FAST_FORWARD or PlaybackState.ACTION_REWIND or if (live) 0 else PlaybackState.ACTION_SEEK_TO)
            .apply { extras.forEach { (k, name, icon) -> addCustomAction(PlaybackState.CustomAction.Builder("$k", name, icon).build()) } }.build())
        if (s != null && picture.first != s.id) {
            picture = s.id to null
            Core.scope.launch {
                val b = Core.io { Core.cover(s.id.toString(), small = false) }
                if (picture.first == s.id && b != null) { picture = s.id to b; shown = ""; update() }
            }
        }
        val title = n.streamTitle.ifEmpty { s?.title ?: "" }
        val key = "${s?.id} $title ${n.lengthMs} ${n.sounding} ${picture.second != null} $extras ${Core.on("note.cover")} ${Core.on("note.keep")} ${listOf("style", "clear", "text", "artist", "keys", "full", "letters", "corner").map { Core.opt("widget.$it") }}"
        if (key == shown) return
        shown = key
        HemWidget.draw(this, picture.second)
        if (s != null) session.setMetadata(MediaMetadata.Builder().putString(MediaMetadata.METADATA_KEY_TITLE, title)
            .putString(MediaMetadata.METADATA_KEY_ARTIST, s.artist).putString(MediaMetadata.METADATA_KEY_ALBUM, s.album)
            .putLong(MediaMetadata.METADATA_KEY_DURATION, if (live) -1 else n.lengthMs)
            .apply { picture.second?.takeIf { Core.on("note.cover") }?.let { putBitmap(MediaMetadata.METADATA_KEY_ALBUM_ART, it) } }.build())
        if (n.sounding || (foreground && Core.on("note.keep"))) front()
        else if (foreground) { // may be swiped away while paused
            foreground = false
            stopForeground(STOP_FOREGROUND_DETACH)
            getSystemService(NotificationManager::class.java).notify(1, card())
        }
    }

    private fun front() {
        val c = card()
        if (Build.VERSION.SDK_INT >= 29) startForeground(1, c, ServiceInfo.FOREGROUND_SERVICE_TYPE_MEDIA_PLAYBACK) else startForeground(1, c)
        foreground = true
    }
    private fun button(icon: Int, title: String, what: String, n: Int = 0) = Notification.Action.Builder(Icon.createWithResource(this, icon), title, press(this, what, n)).build()
    /** The two buttons the listener picked: number, name, picture. */
    private fun extras(): List<Triple<Int, String, Int>> = listOf("note.one", "note.two").map(Core::num).distinct().mapNotNull { n ->
        val s = Core.song; val hearts = Core.num("look.rate") == 3
        when (n) {
            1 -> Triple(n, "Close", R.drawable.ic_close)
            2 -> if (s?.liked == 1) Triple(n, "Remove the like", if (hearts) R.drawable.ic_heart else R.drawable.ic_like) else Triple(n, "Like", if (hearts) R.drawable.ic_heart_off else R.drawable.ic_like_off)
            3 -> if (s?.liked == -1) Triple(n, "Remove the dislike", if (hearts) R.drawable.ic_heart_broken else R.drawable.ic_dislike) else Triple(n, "Dislike", if (hearts) R.drawable.ic_heart_broken_off else R.drawable.ic_dislike_off)
            4 -> Triple(n, "Repeat: ${Core.now.repeat.title}", R.drawable.ic_repeat)
            5 -> Triple(n, "Shuffle: ${Core.now.shuffle.title}", R.drawable.ic_shuffle)
            6 -> Triple(n, "Back 10 seconds", R.drawable.ic_back10)
            7 -> Triple(n, "Forward 10 seconds", R.drawable.ic_forward10)
            8 -> Triple(n, "Previous album or folder", R.drawable.ic_previous_list)
            9 -> Triple(n, "Next album or folder", R.drawable.ic_next_list)
            else -> null
        }
    }
    private fun card(): Notification {
        val s = Core.song
        val on = Core.now.sounding
        return Notification.Builder(this, CHANNEL).setSmallIcon(R.drawable.ic_note).setContentTitle(s?.title ?: getString(R.string.app_name)).setContentText(s?.artist)
            .setLargeIcon(picture.second?.takeIf { Core.on("note.cover") }).setContentIntent(session.controller.sessionActivity).setVisibility(Notification.VISIBILITY_PUBLIC).setOngoing(on).setShowWhen(false)
            .addAction(button(R.drawable.ic_previous, "Previous song", "previous"))
            .addAction(if (on) button(R.drawable.ic_pause, "Pause", "toggle") else button(R.drawable.ic_play, "Play", "toggle"))
            .addAction(button(R.drawable.ic_next, "Next song", "next"))
            .apply { extras().forEach { (n, name, icon) -> addAction(button(icon, name, "extra", n)) } }
            .setStyle(Notification.MediaStyle().setMediaSession(session.sessionToken).setShowActionsInCompactView(0, 1, 2)).build()
    }

    /** Swiped away from the list of open apps. */
    override fun onTaskRemoved(i: Intent?) { if (!Core.now.sounding || Core.on("phone.swipe")) Core.quit(this) }
    override fun onDestroy() {
        Core.watchers -= ::update
        running = null
        tellSession(0)
        unregisterReceiver(asked)
        unregisterReceiver(unplugged)
        contentResolver.unregisterContentObserver(silence)
        audio.abandonAudioFocusRequest(focus)
        if (wake.isHeld) wake.release()
        session.release()
        getSystemService(NotificationManager::class.java).cancel(1)
        super.onDestroy()
    }

    // ---- the lists, for the car and other screens that ask the phone what there is to play
    private var started = false
    override fun onGetRoot(client: String, uid: Int, hints: Bundle?): BrowserRoot? {
        // Song names are private: only this app, the phone itself, and what the phone trusts to control music.
        val trusted = uid == Process.myUid() || uid == Process.SYSTEM_UID || client in Cars && packageManager.getPackagesForUid(uid)?.contains(client) == true ||
            checkPermission(android.Manifest.permission.MEDIA_CONTENT_CONTROL, -1, uid) == PackageManager.PERMISSION_GRANTED
        return if (trusted) BrowserRoot("root", null) else null
    }
    private fun entry(id: String, title: String, detail: String, folder: Boolean) = MediaBrowser.MediaItem(
        MediaDescription.Builder().setMediaId(id).setTitle(title).setSubtitle(detail).build(), if (folder) MediaBrowser.MediaItem.FLAG_BROWSABLE else MediaBrowser.MediaItem.FLAG_PLAYABLE)
    override fun onLoadChildren(parent: String, result: Result<List<MediaBrowser.MediaItem>>) {
        result.detach()
        Core.whenReady {
            result.sendResult(Core.io {
                try {
                    val k = parent.drop(1).substringBefore('|').toIntOrNull()?.let { Kind.entries.getOrNull(it) }
                    when {
                        parent == "root" -> listOf(Kind.Playlist, Kind.Album, Kind.Artist, Kind.Folder, Kind.RecentlyAdded, Kind.MostPlayed, Kind.AllSongs).map { entry("k${it.ordinal}", it.title, "", true) }
                        k == null -> emptyList()
                        k.group && parent[0] == 'k' -> Core.groups(k).take(MOST).map { entry("g${k.ordinal}|${it.key}", it.title, Core.songs(it.songs), true) }
                        else -> ListRef(k, parent.substringAfter('|', "")).let { l -> Core.songs(Core.ids(l).take(MOST)).map { s -> entry("s${s.id}|${l.text()}", s.title, s.artist, false) } }
                    }
                } catch (_: PlayerProblem) { emptyList() }
            })
        }
    }
    private fun chosen(id: String) {
        val song = id.drop(1).substringBefore('|').toLongOrNull() ?: return
        Core.whenReady { Core.playText(id.substringAfter('|'), song) }
    }

    companion object {
        private const val CHANNEL = "player"
        /** Sent by a separate equalizer that started after us: we answer with which sound is ours. */
        const val WHO = "com.hybridelitemafia.unleashed.WHO_PLAYS"
        private const val MOST = 500 // as many as a car screen takes
        private val Cars = setOf("com.google.android.projection.gearhead", "com.google.android.googlequicksearchbox", "com.google.android.carassistant")
        private var running: PlayerService? = null
        /** What a button outside the app does. */
        fun press(c: Context, what: String, n: Int = 0): PendingIntent = PendingIntent.getForegroundService(c, n,
            Intent(c, PlayerService::class.java).setAction(what).putExtra("n", n), PendingIntent.FLAG_IMMUTABLE or PendingIntent.FLAG_UPDATE_CURRENT)
        fun end() { running?.finish() }
        /** Makes sure the service is there while music plays. */
        fun wake(c: Context) {
            if (Core.closing) return
            if (running?.started == true) return
            try { c.startForegroundService(Intent(c, PlayerService::class.java)) }
            catch (_: IllegalStateException) { Core.pause() } // the phone does not allow a start from the background
        }
    }
}
