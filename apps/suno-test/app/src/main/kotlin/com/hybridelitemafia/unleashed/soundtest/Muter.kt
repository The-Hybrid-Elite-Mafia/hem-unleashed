// HEM Unleashed. GPL-3.0-or-later.
package com.hybridelitemafia.unleashed.soundtest

import android.content.Context
import android.media.AudioDeviceInfo
import android.media.AudioManager
import android.media.audiofx.DynamicsProcessing
import kotlin.math.roundToInt

/**
 * Three ways to silence the original so only our copy is heard.
 * By session: turn the app's own sound session all the way down. Clean, but the session number is needed.
 * By main output: turn down the phone's normal music mix. Our copy uses the fast output, which many phones mix separately.
 *   Volume keys keep working. On a phone that mixes both together our copy goes silent too, so ears must confirm it.
 * By swap: media volume to zero, and our copy plays on the alarm channel instead. Phone speaker only: with any headphones
 *   connected Android holds the alarm channel down to the media volume, so our copy would nearly vanish.
 */
class Muter(private val context: Context) {
    private val audio = context.getSystemService(AudioManager::class.java)
    private val saved = context.getSharedPreferences("volumes", Context.MODE_PRIVATE)
    private val effects = HashMap<Int, DynamicsProcessing>()
    val sessions: Set<Int> get() = effects.keys
    private var mix: DynamicsProcessing? = null

    private fun silencer(session: Int): DynamicsProcessing? = try {
        val config = DynamicsProcessing.Config.Builder(
            DynamicsProcessing.VARIANT_FAVOR_FREQUENCY_RESOLUTION, 2, false, 0, false, 0, false, 0, false,
        ).build()
        val e = DynamicsProcessing(Int.MAX_VALUE, session, config)
        e.setInputGainAllChannelsTo(-200f)
        e.enabled = true
        if (e.hasControl()) e else { e.release(); null }
    } catch (_: RuntimeException) {
        null  // This phone refuses it. The status line shows it is not muted.
    }

    /** Session 0 is the phone's normal music mix. True while it is held down. */
    fun muteMix(on: Boolean): Boolean {
        if (on && mix == null) mix = silencer(0)
        if (!on) { mix?.release(); mix = null }
        return mix != null
    }

    fun onSpeaker() = musicDevice()?.type == AudioDeviceInfo.TYPE_BUILTIN_SPEAKER

    /** True if at least one session is held down. */
    fun muteSessions(ids: Set<Int>): Boolean {
        (effects.keys - ids).toList().forEach { effects.remove(it)?.release() }
        for (id in ids - effects.keys) silencer(id)?.let { effects[id] = it }
        return effects.isNotEmpty()
    }

    fun swapVolumes() {
        if (saved.contains("media")) return
        val media = audio.getStreamVolume(AudioManager.STREAM_MUSIC)
        val alarm = audio.getStreamVolume(AudioManager.STREAM_ALARM)
        saved.edit().putInt("media", media).putInt("alarm", alarm).commit()
        val part = media.toFloat() / audio.getStreamMaxVolume(AudioManager.STREAM_MUSIC)
        val alarmLevel = (part * audio.getStreamMaxVolume(AudioManager.STREAM_ALARM)).roundToInt()
        audio.setStreamVolume(AudioManager.STREAM_ALARM, alarmLevel.coerceAtLeast(audio.getStreamMinVolume(AudioManager.STREAM_ALARM)), 0)
        audio.setStreamVolume(AudioManager.STREAM_MUSIC, 0, 0)
    }

    /** The volume keys may turn media back up, which would bring the original back. Move that turn to our channel. */
    fun holdSwap() {
        val up = audio.getStreamVolume(AudioManager.STREAM_MUSIC)
        if (up == 0) return
        audio.setStreamVolume(AudioManager.STREAM_MUSIC, 0, 0)
        audio.adjustStreamVolume(AudioManager.STREAM_ALARM, AudioManager.ADJUST_RAISE, 0)
    }

    /** Puts everything back. Also run when the app opens, in case the phone stopped us halfway. */
    fun release() {
        effects.values.forEach { it.release() }
        effects.clear()
        muteMix(false)
        if (saved.contains("media")) {
            audio.setStreamVolume(AudioManager.STREAM_ALARM, saved.getInt("alarm", 0), 0)
            audio.setStreamVolume(AudioManager.STREAM_MUSIC, saved.getInt("media", 0), 0)
            saved.edit().clear().commit()
        }
    }

    /** Where music is going now. The alarm channel would otherwise add the phone speaker to headphones. */
    fun musicDevice(): AudioDeviceInfo? {
        val order = listOf(
            AudioDeviceInfo.TYPE_BLUETOOTH_A2DP, AudioDeviceInfo.TYPE_BLE_HEADSET, AudioDeviceInfo.TYPE_USB_HEADSET,
            AudioDeviceInfo.TYPE_USB_DEVICE, AudioDeviceInfo.TYPE_WIRED_HEADPHONES, AudioDeviceInfo.TYPE_WIRED_HEADSET,
            AudioDeviceInfo.TYPE_BUILTIN_SPEAKER,
        )
        val all = audio.getDevices(AudioManager.GET_DEVICES_OUTPUTS)
        return order.firstNotNullOfOrNull { t -> all.firstOrNull { it.type == t } }
    }
}
