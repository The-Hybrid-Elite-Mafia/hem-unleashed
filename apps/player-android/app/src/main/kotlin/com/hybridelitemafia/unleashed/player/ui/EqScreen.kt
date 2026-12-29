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
    Color(0xFFFF9A2E), Color(0xFFFFD23F), Color(0xFF3EDC78), Color(0xFF00E5F2), Color(0xFFB388FF),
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
    val limiter: Boolean = true, val limiting: Boolean = false,
)

interface EqActions {
    fun power(on: Boolean) {}
    fun page(p: EqPage) {}
    fun slider(i: Int, db: Float) {}
    fun preamp(db: Float) {}
    fun presets() {}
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
fun EqScreen(e: EqState, act: EqActions, p: PlayerState, player: PlayerActions, onOpenPlayer: () -> Unit, other: @Composable (EqPage) -> Unit = {}) {
    val s = LocalSkin.current
    Column(Modifier.fillMaxSize().background(s.page).statusBarsPadding()) {
        Row(Modifier.fillMaxWidth().padding(start = 20.dp, end = 8.dp, top = 8.dp), verticalAlignment = Alignment.CenterVertically) {
            Txt("Equalizer", display(26, s.text), Modifier.weight(1f))
            Txt(if (e.on) "On" else "Off", body(14, s.text, FontWeight.SemiBold))
            Toggle(e.on, "Equalizer", act::power, Modifier.padding(start = 6.dp), s.warm)
            IconButton(Icons.more, "Equalizer menu", s.soft, act::menu, size = 20.dp)
        }
        Row(Modifier.fillMaxWidth().padding(horizontal = 20.dp, vertical = 8.dp).height(48.dp).clip(RoundedCornerShape(12.dp)).background(s.bar)
            .border(1.dp, s.line, RoundedCornerShape(12.dp))) {
            EqPage.entries.forEach { t ->
                val on = t == e.page
                Box(Modifier.weight(1f).fillMaxHeight().clip(RoundedCornerShape(11.dp)).background(if (on) s.warm else Color.Transparent)
                    .clickable(role = Role.Tab) { act.page(t) }.semantics { selected = on }, Alignment.Center) {
                    Txt(t.title, body(14, if (on) s.onAccent else s.text, FontWeight.SemiBold))
                }
            }
        }
        if (e.page != EqPage.Eq) Box(Modifier.weight(1f)) { other(e.page) }
        else Column(Modifier.weight(1f).padding(horizontal = 20.dp)) {
            EqCurve(e, Modifier.fillMaxWidth().padding(top = 4.dp).height(150.dp))
            if (e.parametric) Bands(e, act, Modifier.weight(1f)) else Sliders(e, act, Modifier.weight(1f))
            Row(verticalAlignment = Alignment.CenterVertically) {
                Txt("Preamp", body(14, s.text, FontWeight.SemiBold))
                Slide("Preamp", (e.preamp + 24) / 48, { act.preamp(it * 48 - 24) }, Modifier.weight(1f).padding(horizontal = 8.dp), .5f, s.warm)
                Box(Modifier.width(64.dp).clickable { act.typeValue(-1, "Preamp") }, Alignment.CenterEnd) { Txt("${signed(e.preamp, 1)} dB", body(14, s.text, FontWeight.SemiBold)) }
            }
            Row(Modifier.padding(top = 4.dp, bottom = 14.dp), horizontalArrangement = Arrangement.spacedBy(8.dp)) {
                Push(e.preset + if (e.changed) " *" else "", act::presets, Modifier.weight(1.7f))
                if (e.parametric) Push("Add band", act::addBand, Modifier.weight(1.1f), Look.Filled, s.warm)
                Push("Save", act::save, Modifier.weight(.9f))
                Push("Limit", act::limiter, Modifier.weight(.9f).semantics { stateDescription = if (!e.limiter) "Off" else if (e.limiting) "Limiting now" else "On" },
                    if (e.limiting) Look.Alarm else if (e.limiter) Look.Chosen else Look.Plain, s.warm)
            }
        }
        MiniPlayer(p, player, onOpenPlayer)
        Column(Modifier.background(s.bar).navigationBarsPadding()) { BottomBar(Tab.Eq, player::tab) }
    }
}

/** The live spectrum with the real curve of everything that is on. */
@Composable
fun EqCurve(e: EqState, modifier: Modifier, range: Float = 15f) {
    val s = LocalSkin.current
    val shape = RoundedCornerShape(12.dp)
    val path = remember { Path() }
    Canvas(modifier.clip(shape).background(s.well).border(1.dp, s.edge, shape).semantics { contentDescription = "Equalizer curve" }) {
        val h = size.height
        fun y(db: Float) = h / 2 - db / range * h / 2 * .92f
        val n = e.spectrum.size
        val w = size.width / maxOf(1, n)
        for (i in 0 until n) {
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
            path.lineTo(size.width, y(0f)); path.lineTo(0f, y(0f)); path.close()
            drawPath(path, c.copy(alpha = .22f))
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
private fun Sliders(e: EqState, act: EqActions, modifier: Modifier) = BoxWithConstraints(modifier.padding(top = 12.dp)) {
    val n = maxOf(1, e.sliderDb.size)
    val each = maxOf(35.dp, maxWidth / n)
    Row(Modifier.fillMaxHeight().horizontalScroll(rememberScrollState(), enabled = each * n > maxWidth + 1.dp)) {
        e.sliderDb.forEachIndexed { i, v ->
            Fader(hz(e.sliderHz[i]), signed(v), v, 15f, .5f, { act.slider(i, it) }, Modifier.width(each).fillMaxHeight())
        }
    }
}

@Composable
private fun Bands(e: EqState, act: EqActions, modifier: Modifier) = LazyRow(modifier.padding(top = 12.dp), horizontalArrangement = Arrangement.spacedBy(10.dp)) {
    itemsIndexed(e.bands) { i, b ->
        val s = LocalSkin.current
        val c = if (b.on) b.color else s.idle
        Column(Modifier.width(170.dp).fillMaxHeight().clip(RoundedCornerShape(12.dp)).background(c).padding(top = 4.dp).background(s.panel)
            .padding(horizontal = 10.dp), horizontalAlignment = Alignment.CenterHorizontally) {
            Row(Modifier.fillMaxWidth(), verticalAlignment = Alignment.CenterVertically) {
                Box(Modifier.weight(1f).heightIn(min = 44.dp).clickable { act.bandShape(i) }, Alignment.CenterStart) { Txt("${i + 1}. ${b.shape}", body(15, s.text, FontWeight.SemiBold)) }
                if (b.locked) Icon(Icons.lock, s.soft, 16.dp)
                Box(Modifier.heightIn(min = 44.dp).clickable { act.bandChannel(i) }.padding(horizontal = 6.dp), Alignment.Center) { Txt(b.channel, body(13, s.soft, FontWeight.SemiBold)) }
                IconButton(Icons.more, "Menu for band ${i + 1}", s.soft, { act.bandMenu(i) }, box = 32.dp, size = 18.dp)
            }
            Row(Modifier.weight(1f), horizontalArrangement = Arrangement.spacedBy(12.dp), verticalAlignment = Alignment.CenterVertically) {
                Fader("Gain", signed(b.gain, 1), b.gain, 15f, .5f, { act.bandGain(i, it) }, Modifier.width(58.dp).fillMaxHeight().padding(bottom = 10.dp).alpha(if (b.hasGain) 1f else .3f), c)
                Column(verticalArrangement = Arrangement.SpaceEvenly, modifier = Modifier.fillMaxHeight()) {
                    Knob("Freq", if (b.freq < 1000) "${b.freq.toInt()} Hz" else "%.1f kHz".format(b.freq / 1000), (Math.log(b.freq / 20) / Math.log(1200.0)).toFloat(),
                        { act.bandFreq(i, it) }, size = 58.dp, tint = c, onType = { act.typeValue(i, "Freq") })
                    Knob("Q", "%.2f".format(b.width), (Math.log(b.width / .1) / Math.log(120.0)).toFloat(), { act.bandWidth(i, it) }, size = 58.dp, tint = c, onType = { act.typeValue(i, "Q") })
                }
            }
        }
    }
}
