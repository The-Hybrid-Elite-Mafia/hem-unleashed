// HEM Unleashed. Copyright (C) 2026 Hybrid Elite Mafia. GPL-3.0-or-later.
package com.hybridelitemafia.unleashed.player

import android.content.Context
import android.media.AudioManager
import androidx.compose.foundation.layout.*
import androidx.compose.runtime.*
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.unit.dp
import com.hybridelitemafia.unleashed.player.ui.*
import kotlinx.coroutines.delay

/** The volume of what the listener hears: the phone's, or the USB DAC's while our own driver plays on it. 0 to 1. */
object Volume {
    private fun phone(c: Context) = c.getSystemService(AudioManager::class.java)!!
    fun now(c: Context): Float = Dac.level() ?: phone(c).let { it.getStreamVolume(AudioManager.STREAM_MUSIC) / it.getStreamMaxVolume(AudioManager.STREAM_MUSIC).toFloat() }
    fun set(c: Context, to: Float) {
        val v = to.coerceIn(0f, 1f)
        if (Dac.level() != null) return Dac.level(v)
        val a = phone(c)
        if (a.isVolumeFixed) { Core.message = "This phone does not let apps change the volume"; return }
        try { a.setStreamVolume(AudioManager.STREAM_MUSIC, Math.round(v * a.getStreamMaxVolume(AudioManager.STREAM_MUSIC)), 0) } catch (_: SecurityException) { Core.message = "The phone keeps the volume where it is right now" }
    }
}
const val BIG_JUMP = .3f

fun Screens.volume() { over = Over.Own("Volume") { close -> VolumePanel { to -> close(); menu("Turn it up to ${Math.round(to * 100)}%?", "That is a big jump. Mind your ears", Choice("Turn it up") { Volume.set(host, to) }, Choice("Leave it") {}) } } }

@Composable
private fun ColumnScope.VolumePanel(ask: (Float) -> Unit) {
    val c = LocalContext.current; val s = LocalSkin.current
    var now by remember { mutableFloatStateOf(Volume.now(c)) }
    LaunchedEffect(Unit) { while (true) { delay(200); now = Volume.now(c) } } // the keys on the side turn it too
    fun go(to: Float) { if (to - Volume.now(c) > BIG_JUMP && Core.on("phone.jump")) ask(to) else { Volume.set(c, to); now = Volume.now(c) } }
    Row(Modifier.fillMaxWidth().padding(horizontal = 14.dp), verticalAlignment = Alignment.CenterVertically) {
        Txt(Dac.now?.name?.takeIf { Dac.level() != null } ?: Core.device.name, body(14, s.soft), Modifier.weight(1f))
        Txt("${Math.round(now * 100)}%", body(20, s.text, FontWeight.Bold))
    }
    Slide("Volume", now, { go(it) }, Modifier.fillMaxWidth())
    Row(Modifier.fillMaxWidth().padding(top = 6.dp), Arrangement.spacedBy(6.dp)) { for (n in listOf(30, 50, 75, 100)) Push("$n%", { go(n / 100f) }, Modifier.weight(1f)) }
}
