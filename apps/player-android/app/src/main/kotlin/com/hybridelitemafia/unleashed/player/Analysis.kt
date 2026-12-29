// HEM Unleashed. Copyright (C) 2026 Hybrid Elite Mafia. GPL-3.0-or-later.
package com.hybridelitemafia.unleashed.player

import android.graphics.Bitmap
import androidx.compose.foundation.*
import androidx.compose.foundation.layout.*
import androidx.compose.foundation.lazy.LazyColumn
import androidx.compose.runtime.*
import androidx.compose.ui.*
import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.geometry.Size
import androidx.compose.ui.graphics.*
import androidx.compose.ui.layout.ContentScale
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.unit.dp
import com.hybridelitemafia.unleashed.player.ui.*
import kotlinx.coroutines.delay
import kotlin.math.*

/** Everything measured in one song. The order matches kAnalyze in bridge.cpp. */
class Measured(u: Unpack) {
    val seconds = u.d(); val rate = u.i(); val bits = u.i(); val channels = u.i(); val lossless = u.flag()
    val lufs = u.d(); val range = u.d(); val momentary = u.d(); val momentaryAt = u.d(); val short = u.d(); val shortAt = u.d(); val gain = u.d()
    val peak = u.d() to u.d(); val truePeak = u.d() to u.d(); val rms = u.d() to u.d(); val dc = u.d() to u.d()
    val crest = u.d(); val plr = u.d(); val dr = u.i(); val clips = u.l(); val clipAt = u.d()
    val silenceStart = u.d(); val silenceEnd = u.d(); val gap = u.d(); val gapAt = u.d(); val gaps = u.i()
    val correlation = u.d(); val correlationMin = u.d(); val mid = u.d(); val side = u.d(); val monoLoss = u.d()
    val bands = List(5) { u.d() }
    val cutoff = u.d(); val usedBits = u.i(); val looksLossy = u.flag(); val looksUpsampled = u.flag(); val padded = u.flag()
    val loudness = u.floats()
    val columns = u.i(); val rows = u.i()
    private val dots = u.raw()

    /** Low notes at the bottom. Dark is quiet, then cyan, then orange for the loudest. */
    val picture: Bitmap? = if (columns < 2) null else Bitmap.createBitmap(IntArray(columns * rows) { i ->
        val v = (dots[i % columns * rows + (rows - 1 - i / columns)].toInt() and 255) / 255f
        val c = if (v < .6f) lerp(DarkSkin.well, DarkSkin.accent, v / .6f) else lerp(DarkSkin.accent, DarkSkin.warm, (v - .6f) / .4f)
        c.toArgb()
    }, columns, rows, Bitmap.Config.ARGB_8888)

    /** What it comes down to, in plain words. True marks something worth a look. */
    fun verdict(): List<Pair<Boolean, String>> = buildList {
        val hz = "%.1f kHz".format(cutoff / 1000)
        if (looksLossy) add(true to "Looks like a lossy file saved as a lossless one: the sound stops at $hz. This is a judgment from the picture, not proof.")
        if (looksUpsampled) add(true to "Looks like a normal file saved at a higher rate: nothing real above $hz.")
        if (padded) add(true to "Says $bits bits but only $usedBits carry anything.")
        if (clips > 0) add(true to "Hits the ceiling $clips times, first at ${time(clipAt)}. Loud peaks are cut flat there.")
        else if (max(truePeak.first, truePeak.second) > 0) add(true to "Peaks between the samples go over 0 dB, so some devices will distort them a little.")
        if (correlationMin < -.5) add(true to "Left and right work against each other in places. On one speaker, parts will get thin or vanish.")
        else if (monoLoss < -4) add(true to "Gets ${"%.1f".format(-monoLoss)} dB quieter on one speaker.")
        if (max(abs(dc.first), abs(dc.second)) > .005) add(true to "The wave sits off center, which wastes loudness.")
        if (silenceStart > 2) add(true to "Starts with ${"%.1f".format(silenceStart)} s of silence.")
        if (silenceEnd > 5) add(true to "Ends with ${"%.1f".format(silenceEnd)} s of silence.")
        if (none { it.first }) add(false to "Nothing wrong found.")
        if (lufs > -70) add(false to when { lufs > -9 -> "Very loud master."; lufs > -12 -> "Loud master."; lufs > -16 -> "Medium loudness, close to what streaming services play at."; else -> "Quiet master with room to breathe." })
    }
}
fun time(s: Double) = clock((s * 1000).toLong())
private fun db(v: Double, unit: String = "dB") = if (v <= -199) "None" else "%.1f $unit".format(v)
private fun db(v: Pair<Double, Double>) = "${db(v.first)} left, ${db(v.second)} right"

@Composable
fun AnalysisPlace(x: Screens, song: Song, open: () -> Unit) {
    val s = LocalSkin.current
    var m by remember { mutableStateOf<Measured?>(null) }
    var bad by remember { mutableStateOf<String?>(null) }
    var part by remember { mutableDoubleStateOf(0.0) }
    LaunchedEffect(Unit) { try { m = Core.io { Measured(Native.ask(Do.Analyze, Pack().l(song.id))) } } catch (e: PlayerProblem) { bad = e.message } }
    LaunchedEffect(Unit) { while (m == null && bad == null) { part = Native.ask(Do.AnalyzeNow).d(); delay(100) } }
    DisposableEffect(Unit) { onDispose { Native.ask(Do.AnalyzeStop) } }
    Page("Song check", { x.back() }, Tab.Library, playerState(), x.player, open) {
        val a = m
        if (a == null) return@Page Column(Modifier.padding(20.dp)) {
            Txt(song.title, body(17, s.text, FontWeight.SemiBold))
            Txt(bad ?: "Listening to the whole song: ${(part * 100).toInt()}%", body(15, if (bad != null) s.alarm else s.soft), Modifier.padding(vertical = 10.dp), 4)
            if (bad == null) Box(Modifier.fillMaxWidth().height(4.dp).background(s.line)) { Box(Modifier.fillMaxHeight().fillMaxWidth(part.toFloat().coerceIn(0f, 1f)).background(s.accent)) }
        }
        LazyColumn(Modifier.weight(1f)) {
            item { Column(Modifier.padding(horizontal = 20.dp)) {
                Txt(song.title, body(17, s.text, FontWeight.SemiBold))
                for ((warn, t) in a.verdict()) Row(Modifier.padding(top = 8.dp)) { Icon(if (warn) Icons.note else Icons.check, if (warn) s.warm else s.good, 18.dp); Txt(t, body(15, s.text), Modifier.padding(start = 10.dp), 6) }
            } }
            if (a.loudness.size > 1) item { Column(Modifier.padding(horizontal = 20.dp, vertical = 14.dp)) {
                Txt("Loudness through the song", body(13, s.soft), Modifier.padding(bottom = 6.dp))
                Canvas(Modifier.fillMaxWidth().height(90.dp).background(s.well)) {
                    val w = size.width / a.loudness.size
                    a.loudness.forEachIndexed { i, l -> val h = ((l + 50) / 50).coerceIn(0f, 1f) * size.height; drawRect(s.accent, Offset(i * w, size.height - h), Size(max(1f, w * .8f), h)) }
                    if (a.lufs > -50) { val y = size.height * (1 - ((a.lufs + 50) / 50).toFloat().coerceIn(0f, 1f)); drawLine(s.warm, Offset(0f, y), Offset(size.width, y), 2.dp.toPx()) }
                }
            } }
            a.picture?.let { p -> item { Column(Modifier.padding(horizontal = 20.dp, vertical = 4.dp)) {
                Txt("Low notes at the bottom, ${if (a.rate >= 1000) "${a.rate / 2000} kHz" else ""} at the top", body(13, s.soft), Modifier.padding(bottom = 6.dp))
                Image(p.asImageBitmap(), "Picture of the sound from low to high", Modifier.fillMaxWidth().height(170.dp), contentScale = ContentScale.FillBounds)
            } } }
            fun part(title: String, vararg f: Pair<String, String>) = item { Column(Modifier.padding(horizontal = 20.dp, vertical = 10.dp)) {
                Txt(title, body(16, s.accent, FontWeight.SemiBold), Modifier.padding(bottom = 4.dp))
                for ((k, v) in f) Row(Modifier.padding(vertical = 4.dp)) { Txt(k, body(14, s.soft), Modifier.width(150.dp), 2); Txt(v, body(14, s.text, FontWeight.Medium), Modifier.weight(1f), 3) }
            } }
            part("Loudness", "Whole song" to db(a.lufs, "LUFS"), "Loudness range" to "%.1f LU".format(a.range), "Loudest moment" to "${db(a.momentary, "LUFS")} at ${time(a.momentaryAt)}",
                "Loudest 3 seconds" to if (a.short <= -199) "Too short" else "${db(a.short, "LUFS")} at ${time(a.shortAt)}", "Change to match others" to if (a.lufs > -70) "%+.1f dB (to -18 LUFS)".format(a.gain) else "None")
            part("Peaks and dynamics", "Highest sample" to db(a.peak), "True peak" to db(a.truePeak).replace("dB", "dBTP"), "Average level" to db(a.rms), "Peak to average" to "%.1f dB".format(a.crest),
                "Peak to loudness" to "%.1f dB".format(a.plr), "Dynamic range" to "DR ${a.dr}", "Cut flat" to if (a.clips > 0) "${a.clips} times" else "Never", "Off center" to "%.3f%% left, %.3f%% right".format(a.dc.first * 100, a.dc.second * 100))
            part("Stereo", "Left and right alike" to "%.2f, lowest %.2f".format(a.correlation, a.correlationMin), "Middle and sides" to "${db(a.mid)}, ${db(a.side)}", "On one speaker" to "%.1f dB".format(a.monoLoss))
            part("Tone", *listOf("Up to 60 Hz", "60 to 250 Hz", "250 Hz to 4 kHz", "4 to 12 kHz", "Above 12 kHz").mapIndexed { i, n -> n to db(a.bands[i]) }.toTypedArray(), "Sound stops at" to if (a.cutoff > 0) "%.1f kHz".format(a.cutoff / 1000) else "Goes all the way up")
            part("File and silence", "File" to listOf("${a.rate / 1000.0} kHz", if (a.bits > 0) "${a.bits} bit" else "lossy", if (a.usedBits > 0) "${a.usedBits} bits in use" else "").filter { it.isNotEmpty() }.joinToString(", "), "Length" to time(a.seconds),
                "Silence at the start" to "%.2f s".format(a.silenceStart), "Silence at the end" to "%.2f s".format(a.silenceEnd), "Silent gaps inside" to if (a.gaps > 0) "${a.gaps}, longest %.1f s at %s".format(a.gap, time(a.gapAt)) else "None")
        }
    }
}
