// HEM Unleashed. Copyright (C) 2026 Hybrid Elite Mafia. GPL-3.0-or-later.
package com.hybridelitemafia.unleashed.player.ui

import androidx.compose.foundation.*
import androidx.compose.foundation.layout.*
import androidx.compose.foundation.lazy.*
import androidx.compose.foundation.shape.*
import androidx.compose.runtime.*
import androidx.compose.ui.*
import androidx.compose.ui.draw.*
import androidx.compose.ui.geometry.*
import androidx.compose.ui.graphics.*
import androidx.compose.ui.semantics.*
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.unit.*

val BandColors = listOf(
    Color(0xFFFF9D1C), Color(0xFFFFD23F), Color(0xFF3EDC78), Color(0xFF19E6FF), Color(0xFFB388FF),
    Color(0xFFFF6FAE), Color(0xFF6EA8FF), Color(0xFFC4E84A),
)

enum class EqPage(val title: String) { Eq("EQ"), Knobs("Tone"), Reverb("Reverb") }

@Immutable
data class BandView(
    val shape: String, val channel: String, val freq: Double, val gain: Float, val width: Float,
    val color: Color, val on: Boolean = true, val locked: Boolean = false, val hasGain: Boolean = true,
)

@Immutable
data class EqState(
    val on: Boolean = true, val page: EqPage = EqPage.Eq, val parametric: Boolean = false,
    val sliderHz: List<Double> = emptyList(), val sliderDb: List<Float> = emptyList(),
    val bands: List<BandView> = emptyList(), val preamp: Float = 0f, val preset: String = "", val changed: Boolean = false,
    /** The real combined curve in dB, evenly spread by pitch from 20 Hz to 20 kHz. */
    val curve: FloatArray = FloatArray(0),
    /** What is playing now, 0 to 1, spread the same way. */
    val spectrum: FloatArray = FloatArray(0),
    val limiter: Boolean = true, val limiting: Boolean = false, val output: String = "",
    /** The list of headphones is in and can be searched. */
    val headphones: Boolean = true,
)

interface EqActions {
    fun power(on: Boolean) {}
    fun page(p: EqPage) {}
    fun slider(i: Int, db: Float) {}
    fun preamp(db: Float) {}
    fun presets() {}
    fun headphones() {}
    fun save() {}
    fun limiter() {}
    fun menu() {}
    fun addBand() {}
    fun bandGain(i: Int, db: Float) {}
    fun bandFreq(i: Int, turn: Float) {}
    fun bandWidth(i: Int, turn: Float) {}
    fun bandShape(i: Int) {}
    fun bandChannel(i: Int) {}
    fun bandMenu(i: Int) {}
    fun typeValue(i: Int, what: String) {}
}

@Composable
fun EqScreen(e: EqState, act: EqActions, p: PlayerState, player: PlayerActions, onOpenPlayer: () -> Unit, keys: (@Composable () -> Unit)? = null, visual: (@Composable (Modifier) -> Unit)? = null, other: @Composable (EqPage) -> Unit = {}) {
    val s = LocalSkin.current
    val a = LocalArmor.current
    Plate(Tab.Eq, player::tab, { MiniPlayer(p, player, onOpenPlayer) }) {
        val wide = LocalWide.current
        Row(Modifier.fillMaxWidth().padding(start = 8.u), Arrangement.spacedBy(16.u), Alignment.Bottom) {
            Glass(Modifier.weight(1f).height(maxOf(172.u, 48.dp)), a.rimScreen, 40) {
                Row(Modifier.fillMaxSize().padding(horizontal = 36.u), verticalAlignment = Alignment.CenterVertically) {
                    Box(Modifier.size(18.u).background(if (e.on) s.good else s.idle, CircleShape))
                    Txt(if (e.on) "Player EQ on" else "Player EQ off", body(14, LocalSkin.current.text, FontWeight.Bold), Modifier.padding(horizontal = 26.u))
                    Column(Modifier.weight(1f), horizontalAlignment = Alignment.End) {
                        Txt(e.output, body(12, LocalSkin.current.soft, FontWeight.Medium))
                        if (e.preset.isNotEmpty()) Txt(e.preset + if (e.changed) " *" else "", body(11, s.warm, FontWeight.SemiBold))
                    }
                }
            }
            Toggle(e.on, "Equalizer", act::power)
            if (wide) RoundKey(Icons.more, "Equalizer menu", act::menu)
        }
        Row(Modifier.fillMaxWidth().padding(top = 18.u, bottom = 10.u)) {
            EqPage.entries.forEach { t ->
                val on = t == e.page
                Push(t.title, { act.page(t) }, Modifier.weight(1f).height(maxOf(178.u, 48.dp)).semantics { selected = on }, if (on) Look.Chosen else Look.Plain, DarkSkin.warm, 15)
            }
            if (p.hasVisuals) Push("Visuals", player::visuals, Modifier.weight(1f).height(maxOf(178.u, 48.dp)), if (p.visuals) Look.Chosen else Look.Plain, size = 15)
        }
        if (e.page == EqPage.Eq && !wide) Sounds(e, act)
        if (e.page != EqPage.Eq) Box(Modifier.weight(1f)) { other(e.page) }
        else if (wide) Row(Modifier.weight(1f)) {
            Column(Modifier.weight(1f).verticalScroll(rememberScrollState())) { EqCurve(e, Modifier.fillMaxWidth().height(if (visual != null) 430.u else 200.u), visual = visual); keys?.invoke(); Spacer(Modifier.height(10.u)); Sounds(e, act); Low(e, act, false) }
            if (e.parametric) Bands(e, act, Modifier.weight(1.2f).fillMaxHeight()) else Sliders(e, act, Modifier.weight(1.2f).fillMaxHeight())
        } else BoxWithConstraints(Modifier.weight(1f)) {
            val tall = visual != null && e.parametric // the knobs of free bands need their full height, so there the page scrolls
            val tight = !tall && e.parametric && maxHeight < 1620.u // a lower curve leaves the knobs their numbers
            val short = tall || maxHeight < if (visual != null) 1390.u else if (e.parametric) maxOf(1330.u, 378.dp) else 960.u
            Column(Modifier.fillMaxSize().then(if (short) Modifier.verticalScroll(rememberScrollState()) else Modifier)) {
                Panel(if (short) Modifier.fillMaxWidth().height(if (tall) 1660.u else if (visual != null) 1180.u else if (e.parametric) maxOf(1040.u, 350.dp) else 860.u) else Modifier.fillMaxWidth().weight(1f), plain = true) {
                    Column(Modifier.fillMaxSize().padding(start = 10.u, end = 10.u, top = 10.u, bottom = if (tight) 12.u else 26.u)) {
                        EqCurve(e, Modifier.fillMaxWidth().height(if (visual != null) 430.u else if (tight) 110.u else 240.u), visual = visual)
                        keys?.invoke()
                        if (e.parametric) Bands(e, act, Modifier.weight(1f)) else Sliders(e, act, Modifier.weight(1f))
                    }
                }
                Panel(Modifier.fillMaxWidth(), plain = true) { Low(e, act, true, tight && !short) }
            }
        }
    }
}

/** Whole sounds to pick from: always in sight, whatever else is on the page. */
@Composable
private fun Sounds(e: EqState, act: EqActions) = Row(Modifier.fillMaxWidth().padding(bottom = 10.u), Arrangement.spacedBy(8.u)) {
    val h = Modifier.height(maxOf(160.u, 48.dp))
    Push("Presets", act::presets, h.weight(1f))
    if (e.headphones) Push("Headphones", act::headphones, h.weight(1.2f))
    Push("Save", act::save, h.weight(.8f))
}

@Composable
private fun Low(e: EqState, act: EqActions, more: Boolean, tight: Boolean = false) = Column(Modifier.padding(horizontal = 22.u, vertical = if (tight) 8.u else 22.u)) {
    val s = LocalSkin.current
    Row(verticalAlignment = Alignment.CenterVertically) {
        Column(Modifier.weight(1f)) {
            Slide("Preamp", (e.preamp + 24) / 48, { act.preamp(it * 48 - 24) }, Modifier.fillMaxWidth(), .5f, DarkSkin.warm)
        }
        if (more) RoundKey(Icons.more, "Equalizer menu", act::menu, Modifier.padding(start = 14.u))
    }
    Row(Modifier.padding(top = 4.u), Arrangement.spacedBy(8.u), Alignment.CenterVertically) {
        val h = Modifier.height(maxOf(150.u, 48.dp))
        Column(Modifier.weight(1.2f).clickable(onClickLabel = "Type a number") { act.typeValue(-1, "Preamp") }.padding(start = 24.u)) {
            Txt("Preamp", body(12, s.soft, FontWeight.Medium))
            Txt("${signed(e.preamp, 1)} dB", body(14, s.text, FontWeight.Bold))
        }
        if (e.parametric) Push("Add band", act::addBand, h.weight(1.3f), Look.Filled)
        Push("Limit", act::limiter, h.weight(1f).semantics { stateDescription = if (!e.limiter) "Off" else if (e.limiting) "Limiting now" else "On" },
            if (e.limiter && e.limiting) Look.Alarm else if (e.limiter) Look.Chosen else Look.Plain, DarkSkin.warm)
    }
}

/** The live spectrum with the real curve of everything that is on. */
@Composable
fun EqCurve(e: EqState, modifier: Modifier, range: Float = 15f, visual: (@Composable (Modifier) -> Unit)? = null) = Glass(modifier, LocalArmor.current.rimScreen, 40) {
    visual?.invoke(Modifier.matchParentSize()) // behind the curve, which stays: the sliders still need it
    val s = LocalSkin.current
    val path = remember { Path() }
    Canvas(Modifier.fillMaxSize().semantics { contentDescription = "Equalizer curve" }) {
        val h = size.height
        fun y(db: Float) = h / 2 - db / range * h / 2 * .92f
        val n = e.spectrum.size
        val w = size.width / maxOf(1, n)
        if (visual == null) for (i in 0 until n) {
            val v = e.spectrum[i].coerceIn(0f, 1f) * h * .9f
            drawRect(s.meter, Offset(i * w + w * .12f, h - v), Size(w * .76f, v))
        }
        for (d in listOf(-10f, -5f, 5f, 10f)) drawLine(s.edge, Offset(0f, y(d)), Offset(size.width, y(d)), 1f)
        drawLine(s.soft, Offset(0f, y(0f)), Offset(size.width, y(0f)), 1.5f)
        if (e.curve.size > 1) {
            path.rewind()
            e.curve.forEachIndexed { i, v ->
                val x = size.width * i / (e.curve.size - 1)
                if (i == 0) path.moveTo(x, y(v)) else path.lineTo(x, y(v))
            }
            val c = if (e.on) s.warm else s.idle
            drawPath(path, c, style = androidx.compose.ui.graphics.drawscope.Stroke(3.dp.toPx(), join = StrokeJoin.Round))
            if (visual == null) { path.lineTo(size.width, y(0f)); path.lineTo(0f, y(0f)); path.close(); drawPath(path, c.copy(alpha = .22f)) }
        }
        if (e.parametric && e.curve.size > 1) e.bands.forEach { b ->
            val f = (Math.log(b.freq / 20) / Math.log(1000.0)).toFloat().coerceIn(0f, 1f)
            val at = Offset(f * size.width, y(e.curve[(f * (e.curve.size - 1)).toInt()]).coerceIn(8.dp.toPx(), h - 8.dp.toPx()))
            drawCircle(s.page, 8.dp.toPx(), at)
            drawCircle(if (b.on) b.color else s.idle, 6.dp.toPx(), at)
        }
    }
}

@Composable
private fun Sliders(e: EqState, act: EqActions, modifier: Modifier) = BoxWithConstraints(modifier.padding(top = 14.u)) {
    val n = maxOf(1, e.sliderDb.size)
    val each = maxOf(104.u, maxWidth / n)
    Row(Modifier.fillMaxHeight().horizontalScroll(rememberScrollState(), enabled = each * n > maxWidth + 1.dp)) {
        e.sliderDb.forEachIndexed { i, v ->
            Fader(hz(e.sliderHz[i]), signed(v), v, 15f, .5f, { act.slider(i, it) }, Modifier.width(each).fillMaxHeight())
        }
    }
}

@Composable
private fun Bands(e: EqState, act: EqActions, modifier: Modifier) = LazyRow(modifier.padding(top = 10.u), horizontalArrangement = Arrangement.spacedBy(4.u)) {
    itemsIndexed(e.bands) { i, b ->
        val s = LocalSkin.current
        val c = if (b.on) b.color else s.idle
        Panel(Modifier.width(700.u).fillMaxHeight(), plain = true) {
            Column(Modifier.fillMaxSize().padding(horizontal = 36.u, vertical = 24.u), horizontalAlignment = Alignment.CenterHorizontally) {
                Box(Modifier.fillMaxWidth().padding(horizontal = 30.u).height(5.u).background(c)) // the same color as its dot on the curve
                Row(Modifier.fillMaxWidth(), verticalAlignment = Alignment.CenterVertically) {
                    Box(Modifier.weight(1f).heightIn(min = 48.dp).clickable { act.bandShape(i) }, Alignment.CenterStart) { Txt("${i + 1}. ${b.shape}", body(14, s.text, FontWeight.SemiBold)) }
                    if (b.locked) Icon(Icons.lock, s.soft, 16.dp)
                    Box(Modifier.heightIn(min = 48.dp).clickable { act.bandChannel(i) }.padding(horizontal = 6.dp), Alignment.Center) { Txt(b.channel, body(13, s.soft, FontWeight.SemiBold)) }
                    RoundKey(Icons.more, "Menu for band ${i + 1}", { act.bandMenu(i) }, hole = 76)
                }
                Row(Modifier.weight(1f), Arrangement.spacedBy(10.u), Alignment.CenterVertically) {
                    Fader("Gain", signed(b.gain, 1), b.gain, 15f, .5f, { act.bandGain(i, it) }, Modifier.width(170.u).fillMaxHeight().alpha(if (b.hasGain) 1f else .3f), if (b.on) DarkSkin.warm else s.idle)
                    BoxWithConstraints(Modifier.weight(1f).fillMaxHeight()) {
                        val big = with(androidx.compose.ui.platform.LocalDensity.current) { ((maxHeight / 2 - 40.dp).toPx() / LocalUnit.current).toInt().coerceIn(150, 300) }
                        Column(Modifier.fillMaxSize(), Arrangement.SpaceEvenly, Alignment.CenterHorizontally) {
                            Knob("Freq", if (b.freq < 1000) "${b.freq.toInt()} Hz" else "%.1f kHz".format(b.freq / 1000), (Math.log(b.freq / 20) / Math.log(1200.0)).toFloat(),
                                { act.bandFreq(i, it) }, size = big, tint = c, onType = { act.typeValue(i, "Freq") })
                            Knob("Q", "%.2f".format(b.width), (Math.log(b.width / .1) / Math.log(120.0)).toFloat(), { act.bandWidth(i, it) }, size = big, tint = c, onType = { act.typeValue(i, "Q") })
                        }
                    }
                }
            }
        }
    }
}
