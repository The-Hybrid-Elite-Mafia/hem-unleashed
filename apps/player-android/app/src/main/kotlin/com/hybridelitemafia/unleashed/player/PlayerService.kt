// HEM Unleashed. Copyright (C) 2026 Hybrid Elite Mafia. GPL-3.0-or-later.
package com.hybridelitemafia.unleashed.player

import android.app.*
import android.content.*
import android.content.pm.ServiceInfo
import android.graphics.Bitmap
import android.graphics.drawable.Icon
import android.media.AudioAttributes
import android.media.AudioFocusRequest
import android.media.AudioManager
import android.media.MediaMetadata
import android.media.session.MediaSession
import android.media.session.PlaybackState
import android.os.*
import kotlinx.coroutines.launch

/** Keeps the music going when the screen is off, and answers the lock screen, headphone buttons and other apps. */
class PlayerService : Service() {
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
        override fun onReceive(c: Context, i: Intent) { if (i.action == AudioManager.ACTION_AUDIO_BECOMING_NOISY) { resumeAfter = false; Core.pause() } }
    }

    override fun onCreate() {
        super.onCreate()
        running = this
        Core.start(this)
        audio = getSystemService(AudioManager::class.java)
        wake = getSystemService(PowerManager::class.java).newWakeLock(PowerManager.PARTIAL_WAKE_LOCK, "hem:music")
        wake.setReferenceCounted(false)
        focus = AudioFocusRequest.Builder(AudioManager.AUDIOFOCUS_GAIN)
            .setAudioAttributes(AudioAttributes.Builder().setUsage(AudioAttributes.USAGE_MEDIA).setContentType(AudioAttributes.CONTENT_TYPE_MUSIC).build())
            .setWillPauseWhenDucked(false)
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
            })
            setSessionActivity(PendingIntent.getActivity(this@PlayerService, 0, Core.open(this@PlayerService), PendingIntent.FLAG_IMMUTABLE))
            isActive = true
        }
        registerReceiver(unplugged, IntentFilter(AudioManager.ACTION_AUDIO_BECOMING_NOISY))
        Core.watchers += ::update
    }

    override fun onStartCommand(i: Intent?, flags: Int, id: Int): Int {
        front() // the system wants this at once, whatever the button says
        when (i?.action) {
            "toggle" -> Core.playPause()
            "next" -> Core.next()
            "previous" -> Core.previous()
            "close" -> { Core.pause(); foreground = false; stopForeground(STOP_FOREGROUND_REMOVE); stopSelf(); return START_NOT_STICKY }
        }
        update()
        return START_NOT_STICKY
    }

    private fun focusChanged(change: Int) {
        when (change) {
            AudioManager.AUDIOFOCUS_GAIN -> { hasFocus = true; Core.duck(1f); if (resumeAfter) { resumeAfter = false; Core.play() } }
            AudioManager.AUDIOFOCUS_LOSS -> { hasFocus = false; resumeAfter = false; Core.pause() }
            AudioManager.AUDIOFOCUS_LOSS_TRANSIENT -> { hasFocus = false; resumeAfter = Core.now.sounding; Core.pause() }
            AudioManager.AUDIOFOCUS_LOSS_TRANSIENT_CAN_DUCK -> Core.duck(.25f)
        }
    }

    private fun update() {
        val n = Core.now
        val s = Core.song
        if (n.sounding) {
            if (!wake.isHeld) wake.acquire(12 * 3600_000L)
            if (!hasFocus) {
                hasFocus = audio.requestAudioFocus(focus) == AudioManager.AUDIOFOCUS_REQUEST_GRANTED
                if (!hasFocus) { Core.message = "The phone is using the sound for a call right now"; Core.pause() }
            }
        } else if (wake.isHeld) wake.release()

        val live = n.lengthMs <= 0
        session.setPlaybackState(PlaybackState.Builder()
            .setState(when (n.play) { Play.Playing -> PlaybackState.STATE_PLAYING; Play.Loading -> PlaybackState.STATE_BUFFERING; Play.Paused -> PlaybackState.STATE_PAUSED; Play.Stopped -> PlaybackState.STATE_STOPPED },
                n.positionMs, if (n.play == Play.Playing) 1f else 0f, n.at)
            .setActions(PlaybackState.ACTION_PLAY or PlaybackState.ACTION_PAUSE or PlaybackState.ACTION_PLAY_PAUSE or PlaybackState.ACTION_STOP or PlaybackState.ACTION_SKIP_TO_NEXT or
                PlaybackState.ACTION_SKIP_TO_PREVIOUS or PlaybackState.ACTION_FAST_FORWARD or PlaybackState.ACTION_REWIND or if (live) 0 else PlaybackState.ACTION_SEEK_TO).build())
        if (s != null && picture.first != s.id) {
            picture = s.id to null
            Core.scope.launch {
                val b = Core.io { Core.cover(s.id.toString(), small = false) }
                if (picture.first == s.id && b != null) { picture = s.id to b; shown = ""; update() }
            }
        }
        val title = n.streamTitle.ifEmpty { s?.title ?: "" }
        val key = "${s?.id} $title ${n.lengthMs} ${n.sounding} ${picture.second != null}"
        if (key == shown) return
        shown = key
        if (s != null) session.setMetadata(MediaMetadata.Builder().putString(MediaMetadata.METADATA_KEY_TITLE, title)
            .putString(MediaMetadata.METADATA_KEY_ARTIST, s.artist).putString(MediaMetadata.METADATA_KEY_ALBUM, s.album)
            .putLong(MediaMetadata.METADATA_KEY_DURATION, if (live) -1 else n.lengthMs)
            .apply { picture.second?.let { putBitmap(MediaMetadata.METADATA_KEY_ALBUM_ART, it) } }.build())
        if (n.sounding) front()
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
    private fun button(icon: Int, title: String, what: String) = Notification.Action.Builder(Icon.createWithResource(this, icon), title,
        PendingIntent.getForegroundService(this, 0, Intent(this, PlayerService::class.java).setAction(what), PendingIntent.FLAG_IMMUTABLE)).build()
    private fun card(): Notification {
        val s = Core.song
        val on = Core.now.sounding
        return Notification.Builder(this, CHANNEL).setSmallIcon(R.drawable.ic_note).setContentTitle(s?.title ?: getString(R.string.app_name)).setContentText(s?.artist)
            .setLargeIcon(picture.second).setContentIntent(session.controller.sessionActivity).setVisibility(Notification.VISIBILITY_PUBLIC).setOngoing(on).setShowWhen(false)
            .addAction(button(R.drawable.ic_previous, "Previous song", "previous"))
            .addAction(if (on) button(R.drawable.ic_pause, "Pause", "toggle") else button(R.drawable.ic_play, "Play", "toggle"))
            .addAction(button(R.drawable.ic_next, "Next song", "next"))
            .addAction(button(R.drawable.ic_close, "Close", "close"))
            .setStyle(Notification.MediaStyle().setMediaSession(session.sessionToken).setShowActionsInCompactView(0, 1, 2)).build()
    }

    override fun onTaskRemoved(i: Intent?) { if (!Core.now.sounding) stopSelf() }
    override fun onDestroy() {
        Core.watchers -= ::update
        running = null
        unregisterReceiver(unplugged)
        audio.abandonAudioFocusRequest(focus)
        if (wake.isHeld) wake.release()
        session.release()
        getSystemService(NotificationManager::class.java).cancel(1)
        super.onDestroy()
    }
    override fun onBind(i: Intent?): IBinder? = null

    companion object {
        private const val CHANNEL = "player"
        private var running: PlayerService? = null
        /** Makes sure the service is there while music plays. */
        fun wake(c: Context) {
            if (running != null) return
            try { c.startForegroundService(Intent(c, PlayerService::class.java)) }
            catch (_: IllegalStateException) { Core.pause() } // the phone does not allow a start from the background
        }
    }
}
