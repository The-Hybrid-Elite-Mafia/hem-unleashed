// HEM Unleashed. GPL-3.0-or-later. A stand-in music app for testing: plays 1000 Hz at half of full scale.
// Extras: announce (tell equalizers the session number), block (refuse capture, as some apps do).
package com.hybridelitemafia.unleashed.tone

import android.app.Activity
import android.app.Notification
import android.app.NotificationChannel
import android.app.NotificationManager
import android.app.Service
import android.content.Intent
import android.media.AudioAttributes
import android.media.AudioFormat
import android.media.AudioTrack
import android.media.audiofx.AudioEffect
import android.os.Bundle
import android.os.IBinder
import kotlin.math.PI
import kotlin.math.sin

class ToneActivity : Activity() {
    override fun onCreate(b: Bundle?) { super.onCreate(b); go(intent) }
    override fun onNewIntent(i: Intent) { super.onNewIntent(i); go(i) }
    private fun go(i: Intent) {
        stopService(Intent(this, ToneService::class.java))
        if (!i.getBooleanExtra("stop", false)) startForegroundService(Intent(this, ToneService::class.java).putExtras(i))
    }
}

class ToneService : Service() {
    private var track: AudioTrack? = null
    override fun onBind(i: Intent?): IBinder? = null
    override fun onStartCommand(i: Intent?, f: Int, id: Int): Int {
        getSystemService(NotificationManager::class.java).createNotificationChannel(NotificationChannel("t", "Tone", NotificationManager.IMPORTANCE_LOW))
        startForeground(1, Notification.Builder(this, "t").setSmallIcon(android.R.drawable.ic_media_play).setContentTitle("Tone").build())
        val rate = 48000
        val x = ShortArray(rate * 2) { (16384 * sin(2 * PI * 1000 * (it / 2) / rate)).toInt().toShort() }
        val policy = if (i?.getBooleanExtra("block", false) == true) AudioAttributes.ALLOW_CAPTURE_BY_NONE else AudioAttributes.ALLOW_CAPTURE_BY_ALL
        val t = AudioTrack.Builder().setTransferMode(AudioTrack.MODE_STATIC).setBufferSizeInBytes(x.size * 2)
            .setAudioFormat(AudioFormat.Builder().setSampleRate(rate).setEncoding(AudioFormat.ENCODING_PCM_16BIT).setChannelMask(AudioFormat.CHANNEL_OUT_STEREO).build())
            .setAudioAttributes(AudioAttributes.Builder().setUsage(AudioAttributes.USAGE_MEDIA).setContentType(AudioAttributes.CONTENT_TYPE_MUSIC).setAllowedCapturePolicy(policy).build())
            .build()
        t.write(x, 0, x.size)
        t.setLoopPoints(0, rate, -1)
        t.play()
        track = t
        if (i?.getBooleanExtra("announce", false) == true)
            sendBroadcast(Intent(AudioEffect.ACTION_OPEN_AUDIO_EFFECT_CONTROL_SESSION)
                .putExtra(AudioEffect.EXTRA_AUDIO_SESSION, t.audioSessionId).putExtra(AudioEffect.EXTRA_PACKAGE_NAME, packageName))
        return START_NOT_STICKY
    }
    override fun onDestroy() { track?.release(); super.onDestroy() }
}
