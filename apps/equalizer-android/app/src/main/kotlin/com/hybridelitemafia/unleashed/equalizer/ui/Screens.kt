// HEM Unleashed. Copyright (C) 2026 Hybrid Elite Mafia. GPL-3.0-or-later.
package com.hybridelitemafia.unleashed.equalizer.ui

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
import com.hybridelitemafia.unleashed.equalizer.*
import kotlin.math.*

enum class Tab(val title: String) { Eq("EQ"), Apps("Apps"), Presets("Presets"), Menu("Menu") }
enum class EqPage(val title: String) { Eq("EQ"), Tone("Tone"), Comp("Comp") }

@Immutable
data class AppRow(val id: String, val name: String, val seen: String, val playing: Boolean = false, val on: Boolean = false, val icon: ImageBitmap? = null)
@Immutable
data class PresetRow(val name: String, val mine: Boolean, val goesWith: String = "", val sound: Sound = Sound()) { fun curve() = sound.picture(80) }

@Immutable
data class EqState(
    val on: Boolean = true,
    /** Name of the app we sit on, or empty when it is everything the phone plays. */
    val target: String = "", val working: Boolean = false, val output: String = "",
    val tab: Tab = Tab.Eq, val page: EqPage = EqPage.Eq,
    val sound: Sound = Sound(), val curve: FloatArray = FloatArray(0),
    /** What the phone is playing now, 0 to 1, spread by pitch like the curve. Empty when the phone gives none. Asked for only while drawing, so the bars move without rebuilding the screen. */
    val spectrum: () -> FloatArray = { NoBars },
    val preset: String = "", val changed: Boolean = false, val limiter: Boolean = true, val balance: Double = 0.0, val squeeze: Squeeze = Squeeze(),
    val locked: Set<Int> = emptySet(),
    /** True once the one-time permission is given, so single apps can be picked. */
    val canPick: Boolean = false, val everything: Boolean = true, val canDraw: Boolean = true, val problem: String = "",
    val volume: Int = 0, val volumeMost: Int = 15, val eqShown: Shown = Shown.Db, val toneShown: Shown = Shown.Db, val quote: String = "", val apps: List<AppRow> = emptyList(), val presets: List<PresetRow> = emptyList(),
)

interface EqActions {
    fun power(on: Boolean) {}
    fun tab(t: Tab) {}
    fun page(p: EqPage) {}
    fun sound(s: Sound) {}
    fun squeeze(s: Squeeze) {}
    fun balance(v: Double) {}
    fun limiter(on: Boolean) {}
    fun volume(v: Int) {}
    fun reset() {}
    fun addBand() {}
    fun everything(on: Boolean) {}
    fun save() {}
    fun eqMenu() {}
    fun bandMenu(i: Int) {}
    fun bandShape(i: Int) {}
    fun bandSide(i: Int) {}
    fun type(title: String, now: Double, done: (Double) -> Unit) {}
    fun app(id: String, on: Boolean) {}
    fun appPage(id: String) {}
    fun moreApps() {}
    fun permission() {}
    fun preset(name: String) {}
    fun presetMenu(name: String) {}
    fun bringIn() {}
    fun visuals() {}
    fun quit() {}
}

val BandColors = listOf(
    Color(0xFFFF9D1C), Color(0xFFFFD23F), Color(0xFF3EDC78), Color(0xFF19E6FF), Color(0xFFB388FF), Color(0xFFFF6FAE), Color(0xFF6EA8FF), Color(0xFFC4E84A),
)

/** The four main screens. */
@Composable
fun Main(e: EqState, act: EqActions, menu: @Composable ColumnScope.() -> Unit = {}) = Plate(e.tab, act::tab, { if (e.tab == Tab.Eq) Column { Quote(e.quote); if (e.page != EqPage.Eq) Curve(e, Modifier.fillMaxWidth().height(260.u)) } }) {
    when (e.tab) {
        Tab.Eq -> EqTab(e, act)
        Tab.Apps -> AppsTab(e, act)
        Tab.Presets -> PresetsTab(e, act)
        Tab.Menu -> { TitleRow("Menu", back = null); Glass(Modifier.weight(1f).fillMaxWidth()) { Column(Modifier.fillMaxSize(), content = menu) } }
    }
}

/** The line of the day. */
@Composable
private fun Quote(words: String) {
    if (words.isEmpty()) return
    Box(Modifier.fillMaxWidth().heightIn(min = 96.u).padding(horizontal = 40.u, vertical = 6.u), Alignment.Center) { Txt(words, body(13, LocalSkin.current.soft, FontWeight.Medium, 17.sp).merge(centered), lines = 3) }
}

@Composable
private fun ColumnScope.EqTab(e: EqState, act: EqActions) {
    val wide = LocalWide.current
    Row(Modifier.fillMaxWidth().padding(start = 8.u, top = if (wide) 14.u else 0.dp), Arrangement.spacedBy(16.u), Alignment.Bottom) {
        Glass(Modifier.weight(1f).height(max(172.u, 48.dp)).clickable(role = Role.Button) { act.tab(Tab.Apps) }, LocalArmor.current.rimScreen, 40) {
            val s = LocalSkin.current
            val told = if (!e.on) "Turned off" else e.problem.ifEmpty { if (!e.working) "Waiting for sound" else "Working on ${e.target.ifEmpty { "everything" }}" }
            Row(Modifier.fillMaxSize().padding(horizontal = 36.u), verticalAlignment = Alignment.CenterVertically) {
                Box(Modifier.size(18.u).background(if (!e.on) s.idle else if (e.problem.isNotEmpty()) s.alarm else if (e.working) s.good else s.idle, CircleShape))
                Column(Modifier.padding(horizontal = 26.u).weight(1f)) {
                    Txt(told, body(if (wide) 14 else 13, s.text, FontWeight.Bold))
                    if (!wide && e.problem.isEmpty()) Txt(e.output, body(11, s.soft, FontWeight.Medium))
                }
                if (wide && e.problem.isEmpty()) Txt(e.output, body(12, s.soft, FontWeight.Medium), Modifier.widthIn(max = 330.u))
            }
        }
        Toggle(e.on, "Equalizer", act::power)
        if (wide && e.page == EqPage.Eq) RoundKey(Icons.more, "Equalizer menu", act::eqMenu)
        RoundKey(Icons.close, "Close the app", act::quit)
    }
    BoxWithConstraints(Modifier.weight(1f)) {
        val h = maxHeight
        val short = !wide && h < max(1450.u, 520.dp)
        Column(Modifier.fillMaxSize()) {
            if (!wide && !short) Quote(e.quote)
            Row(Modifier.fillMaxWidth().padding(top = if (e.quote.isEmpty() || short || wide) 18.u else 0.dp, bottom = 10.u)) {
                EqPage.entries.forEach { t ->
                    val on = t == e.page
                    Push(t.title, { act.page(t) }, Modifier.weight(1f).height(max(if (wide) 140.u else 178.u, 48.dp)).semantics { selected = on; if (t == EqPage.Comp) stateDescription = if (e.squeeze.on) "Compressor on" else "Compressor off" }, if (on || t == EqPage.Comp && e.squeeze.on) Look.Chosen else Look.Plain, if (on) DarkSkin.warm else DarkSkin.accent, size = 15) // blue: it is working on the sound
                }
                val on = LocalShow.current != null
                Push("Visuals", act::visuals, Modifier.weight(1.15f).height(max(if (wide) 140.u else 178.u, 48.dp)).semantics { selected = on }, if (on) Look.Chosen else Look.Plain, DarkSkin.accent, size = 15)
            }
            when (e.page) {
                EqPage.Eq -> EqPageView(e, act, short)
                EqPage.Tone -> TonePage(e, act, short)
                EqPage.Comp -> CompPage(e, act, short)
            }
        }
    }
}

@Composable
private fun ColumnScope.EqPageView(e: EqState, act: EqActions, short: Boolean) {
    val rows: @Composable (Modifier) -> Unit = { m -> if (e.sound.parametric) Bands(e, act, m) else Sliders(e, act, m) }
    val show = LocalShow.current
    if (LocalWide.current) Row(Modifier.weight(1f)) {
        Column(Modifier.weight(1f).verticalScroll(rememberScrollState())) { if (show != null) VisualsWindow(show, max(420.u, 120.dp)) else Curve(e, Modifier.fillMaxWidth().height(200.u)); Low(e, act, false) }
        rows(Modifier.weight(1.2f).fillMaxHeight())
    } else Column(Modifier.weight(1f).then(if (short) Modifier.verticalScroll(rememberScrollState()) else Modifier)) {
        if (short) Quote(e.quote)
        Panel(if (short) Modifier.fillMaxWidth().height(if (show != null) max(1300.u, 480.dp) else max(900.u, 330.dp)) else Modifier.fillMaxWidth().weight(1f), plain = true) {
            Column(Modifier.fillMaxSize().padding(start = 10.u, end = 10.u, top = 10.u, bottom = 26.u)) {
                if (show != null) VisualsWindow(show, max(520.u, 170.dp)) else Curve(e, Modifier.fillMaxWidth().height(240.u))
                rows(Modifier.weight(1f))
            }
        }
        Panel(Modifier.fillMaxWidth(), plain = true) { Low(e, act, true) }
    }
}

/** Preamp and the buttons under the sliders. */
@Composable
private fun Low(e: EqState, act: EqActions, more: Boolean) = Column(Modifier.padding(22.u)) {
    val s = LocalSkin.current
    val x = e.sound
    Row(verticalAlignment = Alignment.CenterVertically) {
        Column(Modifier.weight(1f)) {
            Slide("Preamp", ((x.preamp + 24) / 48).toFloat(), { act.sound(x.copy(preamp = round((it * 48 - 24) * 2.0) / 2)) }, Modifier.fillMaxWidth(), .5f)
            Row(Modifier.fillMaxWidth().clickable { act.type("Preamp in dB", x.preamp) { act.sound(x.copy(preamp = it.coerceIn(-24.0, 24.0))) } }.padding(horizontal = 24.u).padding(bottom = 6.u)) {
                Txt("Preamp", body(13, s.soft, FontWeight.Medium), Modifier.weight(1f))
                Txt("${signed(x.preamp.toFloat(), 1)} dB", body(14, s.text, FontWeight.Bold))
            }
        }
        if (more) RoundKey(Icons.more, "Equalizer menu", act::eqMenu, Modifier.padding(start = 14.u))
    }
    Row(Modifier.padding(top = 4.u), Arrangement.spacedBy(8.u)) {
        val h = Modifier.height(max(170.u, 48.dp))
        Push(e.preset.ifEmpty { "Presets" } + if (e.changed) " *" else "", { act.tab(Tab.Presets) }, h.weight(1.6f))
        if (x.parametric) Push("Add band", act::addBand, h.weight(1.2f), Look.Filled)
        Push("Save", act::save, h.weight(1f))
        Push("Limit", { act.limiter(!e.limiter) }, h.weight(1f).semantics { stateDescription = if (e.limiter) "On" else "Off" }, if (e.limiter) Look.Chosen else Look.Plain)
    }
}

/** What is playing now behind the real curve of everything that is on. */
@Composable
fun Curve(e: EqState, modifier: Modifier, range: Float = 15f) = Glass(modifier, LocalArmor.current.rimScreen, 40) {
    val s = LocalSkin.current
    val path = remember { Path() }
    Canvas(Modifier.fillMaxSize().semantics { contentDescription = "Equalizer curve" }) {
        val h = size.height
        fun y(db: Float) = h / 2 - (db / range * h / 2 * .92f).coerceIn(-h / 2 * .97f, h / 2 * .97f)
        val bars = e.spectrum()
        val n = bars.size
        val w = size.width / max(1, n)
        for (i in 0 until n) {
            val v = bars[i].coerceIn(0f, 1f) * h * .9f
            drawRect(Bar, Offset(i * w + w * .12f, h - v), Size(w * .76f, v))
        }
        for (d in listOf(-10f, -5f, 5f, 10f)) drawLine(s.edge, Offset(0f, y(d)), Offset(size.width, y(d)), 1f)
        drawLine(s.soft, Offset(0f, y(0f)), Offset(size.width, y(0f)), 1.5f)
        line(e.curve, path) { y(it) }
        if (e.curve.size > 1) {
            val c = if (e.on) s.warm else s.idle
            drawPath(path, c, style = androidx.compose.ui.graphics.drawscope.Stroke(2.5.dp.toPx(), join = StrokeJoin.Round))
            path.lineTo(size.width, y(0f)); path.lineTo(0f, y(0f)); path.close()
            drawPath(path, c.copy(alpha = .22f))
            if (e.sound.parametric) e.sound.bands.forEachIndexed { i, b ->
                val f = (ln(b.hz / 20) / ln(1000.0)).toFloat().coerceIn(0f, 1f)
                val at = Offset(f * size.width, y(e.curve[(f * (e.curve.size - 1)).toInt()]).coerceIn(8.dp.toPx(), h - 8.dp.toPx()))
                drawCircle(s.page, 8.dp.toPx(), at)
                drawCircle(if (b.on) BandColors[i % BandColors.size] else s.idle, 6.dp.toPx(), at)
            }
        }
    }
}
private val NoBars = FloatArray(0)
private val Bar = Color(0xFF178A99)

private fun androidx.compose.ui.graphics.drawscope.DrawScope.line(v: FloatArray, path: Path, y: (Float) -> Float) {
    path.rewind()
    v.forEachIndexed { i, d -> val x = size.width * i / (v.size - 1); if (i == 0) path.moveTo(x, y(d)) else path.lineTo(x, y(d)) }
}

private fun written(how: Shown, v: Double, most: Double, digits: Int = if (v % 1.0 == 0.0) 0 else 1) = when (how) {
    Shown.Db -> signed(v.toFloat(), digits)
    Shown.Percent -> "${(v / most * 100).roundToInt()}%"
    Shown.Hidden -> ""
}

@Composable
private fun Sliders(e: EqState, act: EqActions, modifier: Modifier) = BoxWithConstraints(modifier.padding(top = 14.u)) {
    val x = e.sound
    val each = max(104.u, maxWidth / max(1, x.sliders.size))
    Row(Modifier.fillMaxHeight().horizontalScroll(rememberScrollState(), enabled = each * x.sliders.size > maxWidth + 1.dp)) {
        x.sliders.forEachIndexed { i, (f, g) ->
            Fader(hz(f), written(e.eqShown, g, 15.0), g.toFloat(), 15f, .5f,
                { v -> act.sound(x.copy(sliders = x.sliders.mapIndexed { k, o -> if (k == i) f to round(v * 2.0) / 2 else o })) }, Modifier.width(each).fillMaxHeight())
        }
    }
}

@Composable
private fun Bands(e: EqState, act: EqActions, modifier: Modifier) = LazyRow(modifier.padding(top = 10.u), horizontalArrangement = Arrangement.spacedBy(4.u)) {
    val x = e.sound
    itemsIndexed(x.bands) { i, b ->
        val s = LocalSkin.current
        val c = if (b.on) BandColors[i % BandColors.size] else s.idle
        fun set(n: Band) { if (i !in e.locked) act.sound(x.copy(bands = x.bands.mapIndexed { k, o -> if (k == i) n else o })) }
        Panel(Modifier.width(max(700.u, 205.dp)).fillMaxHeight(), plain = true) {
            Column(Modifier.fillMaxSize().padding(horizontal = 36.u, vertical = 24.u), horizontalAlignment = Alignment.CenterHorizontally) {
                Box(Modifier.fillMaxWidth().padding(horizontal = 30.u).height(5.u).background(c)) // the same color as its dot on the curve
                Row(Modifier.fillMaxWidth(), verticalAlignment = Alignment.CenterVertically) {
                    Box(Modifier.weight(1f).heightIn(min = 48.dp).clickable { act.bandShape(i) }, Alignment.CenterStart) { Txt("${i + 1}. ${Shapes[b.shape]}", body(14, s.text, FontWeight.SemiBold)) }
                    if (i in e.locked) Icon(Icons.lock, s.soft, 16.dp)
                    Box(Modifier.heightIn(min = 48.dp).clickable { act.bandSide(i) }.padding(horizontal = 6.dp), Alignment.Center) { Txt(Sides[b.side], body(13, s.soft, FontWeight.SemiBold)) }
                    RoundKey(Icons.more, "Menu for band ${i + 1}", { act.bandMenu(i) }, hole = 76)
                }
                Row(Modifier.weight(1f), Arrangement.spacedBy(10.u), Alignment.CenterVertically) {
                    Fader("Gain", signed(b.db.toFloat(), 1), b.db.toFloat(), 15f, .5f, { if (b.hasGain) set(b.copy(db = round(it * 10.0) / 10)) }, Modifier.width(170.u).fillMaxHeight().alpha(if (b.hasGain) 1f else .3f), if (b.on) DarkSkin.warm else s.idle)
                    BoxWithConstraints(Modifier.weight(1f).fillMaxHeight()) {
                        val big = units(maxHeight / 2 - 40.dp).coerceIn(130, 300)
                        Column(Modifier.fillMaxSize(), Arrangement.SpaceEvenly, Alignment.CenterHorizontally) {
                            Freq.Knob("Freq", b.hz, { set(b.copy(hz = it)) }, act, big, c)
                            Width.Knob("Q", b.q, { set(b.copy(q = it)) }, act, big, c)
                        }
                    }
                }
            }
        }
    }
}
@Composable
private fun units(d: Dp): Int = with(androidx.compose.ui.platform.LocalDensity.current) { (d.toPx() / LocalUnit.current).toInt() }

/** What a knob covers and how it is written. */
class Dial(private val least: Double, private val most: Double, private val start: Double, private val log: Boolean = false, private val unit: String = "", private val shown: (Double) -> String) {
    fun turn(v: Double) = (if (log) ln(v / least) / ln(most / least) else (v - least) / (most - least)).toFloat().coerceIn(0f, 1f)
    fun value(t: Float) = if (log) least * (most / least).pow(t.toDouble()) else least + t * (most - least)

    @Composable
    fun Knob(name: String, v: Double, set: (Double) -> Unit, act: EqActions, size: Int, tint: Color = DarkSkin.warm, modifier: Modifier = Modifier, written: String = shown(v)) =
        Knob(name, written, turn(v), { set(value(it)) }, modifier, size, tint, { set(start) }, { act.type(name + if (unit.isEmpty()) "" else " in $unit", v) { set(it.coerceIn(least, most)) } })
}
private fun f(p: String, v: Double) = p.format(java.util.Locale.US, v)
private val db = { v: Double -> "${signed(v.toFloat(), if (abs(v - round(v)) < .05) 0 else 1)} dB" }
private val pitch = { v: Double -> if (v < 1000) "${v.roundToInt()} Hz" else if (v / 1000 % 1 < .05) "${(v / 1000).toInt()} kHz" else f("%.1f kHz", v / 1000) }
private val time = { v: Double -> if (v < 10) f("%.1f ms", v) else "${v.roundToInt()} ms" }
private val Freq = Dial(20.0, 24000.0, 1000.0, true, "Hz", pitch)
private val Width = Dial(.1, 12.0, 1.5, true) { f("%.2f", it) }
private val Bass = Dial(-22.5, 22.5, 0.0, unit = "dB", shown = db)
private val BassHz = Dial(20.0, 250.0, 90.0, true, "Hz", pitch)
private val BassQ = Dial(.1, 2.0, .8) { f("%.2f", it) }
private val Treble = Dial(-15.0, 15.0, 0.0, unit = "dB", shown = db)
private val TrebleHz = Dial(5000.0, 15000.0, 10000.0, true, "Hz", pitch)
private val TrebleQ = Dial(.1, 2.0, .6) { f("%.2f", it) }
private val Threshold = Dial(-80.0, 0.0, -24.0, unit = "dB", shown = db)
private val Ratio = Dial(1.0, 50.0, 4.0, true) { f("%.1f", it) }
private val Gain = Dial(0.0, 40.0, 0.0, unit = "dB", shown = db)
private val Attack = Dial(1.0, 500.0, 2.5, true, "ms", time)
private val Release = Dial(1.0, 2000.0, 60.0, true, "ms", time)
private val CompHz = Dial(40.0, 20000.0, 20000.0, true, "Hz", pitch)
private val Knee = Dial(0.0, 24.0, 6.0, unit = "dB", shown = db)
private val Gate = Dial(-90.0, 0.0, -90.0, unit = "dB") { if (it <= -89.9) "Off" else "${it.roundToInt()} dB" }
private val Expand = Dial(1.0, 50.0, 1.0, true) { f("%.1f", it) }

/** Two panels of knobs: `rows` rows above and one below, as big as the screen lets them be. */
@Composable
private fun ColumnScope.Knobs(title: String, on: Boolean, flip: (Boolean) -> Unit, short: Boolean, above: List<@Composable RowScope.(Int) -> Unit>, below: @Composable RowScope.(Int) -> Unit) = BoxWithConstraints(Modifier.weight(1f)) {
    val s = LocalSkin.current
    val words = 46.dp // the name above a knob and the value below it
    val room = units((maxHeight - words * 3) / 3) - 150
    val scroll = short || LocalWide.current || room < 220
    val size = if (scroll) 290 else min(room, 340)
    Column(if (scroll) Modifier.fillMaxSize().verticalScroll(rememberScrollState()) else Modifier.fillMaxSize()) {
        Panel(if (scroll) Modifier.fillMaxWidth() else Modifier.fillMaxWidth().weight(1f)) {
            Column((if (scroll) Modifier.fillMaxWidth() else Modifier.fillMaxSize()).padding(horizontal = 24.u, vertical = 26.u), if (scroll) Arrangement.spacedBy(24.u) else Arrangement.SpaceEvenly) {
                Row(Modifier.fillMaxWidth().padding(start = 24.u, end = 14.u), verticalAlignment = Alignment.CenterVertically) {
                    Txt(title, body(18, s.text, FontWeight.Bold), Modifier.weight(1f))
                    Toggle(on, title, flip)
                }
                above.forEach { r -> Row(Modifier.fillMaxWidth()) { r(size) } }
            }
        }
        Panel(Modifier.fillMaxWidth()) { Row(Modifier.fillMaxWidth().padding(horizontal = 24.u, vertical = 40.u), verticalAlignment = Alignment.CenterVertically) { below(size) } }
    }
}

@Composable
private fun ColumnScope.TonePage(e: EqState, act: EqActions, short: Boolean) {
    val x = e.sound
    fun say(v: Double, most: Double) = if (e.toneShown == Shown.Db) db(v) else written(e.toneShown, v, most)
    Knobs("Bass and treble", x.toneOn, { act.sound(x.copy(toneOn = it)) }, short, listOf(
        { k ->
            Bass.Knob("Bass", x.bass, { act.sound(x.copy(bass = it)) }, act, k, modifier = Modifier.weight(1f), written = say(x.bass, 22.5))
            BassHz.Knob("Bass point", x.bassHz, { act.sound(x.copy(bassHz = it)) }, act, k, modifier = Modifier.weight(1f))
            BassQ.Knob("Bass width", x.bassQ, { act.sound(x.copy(bassQ = it)) }, act, k, modifier = Modifier.weight(1f))
        },
        { k ->
            Treble.Knob("Treble", x.treble, { act.sound(x.copy(treble = it)) }, act, k, modifier = Modifier.weight(1f), written = say(x.treble, 15.0))
            TrebleHz.Knob("Treble point", x.trebleHz, { act.sound(x.copy(trebleHz = it)) }, act, k, modifier = Modifier.weight(1f))
            TrebleQ.Knob("Treble width", x.trebleQ, { act.sound(x.copy(trebleQ = it)) }, act, k, modifier = Modifier.weight(1f))
        }),
    ) { k ->
        val b = e.balance
        Knob("Balance", if (b == 0.0) "Center" else "${(abs(b) * 100).roundToInt()}% ${if (b < 0) "left" else "right"}", ((b + 1) / 2).toFloat(), { t -> act.balance((t * 2.0 - 1).let { if (abs(it) < .04) 0.0 else it }) },
            Modifier.weight(1f), k, DarkSkin.accent, { act.balance(0.0) }, { act.type("Balance, -100 left to 100 right", b * 100) { act.balance((it / 100).coerceIn(-1.0, 1.0)) } })
        val most = max(1, e.volumeMost)
        Knob("Volume", "${e.volume} of $most", e.volume / most.toFloat(), { act.volume((it * most).roundToInt()) }, Modifier.weight(1f), k, DarkSkin.accent, {}, { act.type("Volume, 0 to $most", e.volume.toDouble()) { act.volume(it.roundToInt().coerceIn(0, most)) } })
        Push("Reset", act::reset, Modifier.weight(1f).padding(horizontal = 14.u).height(max(170.u, 48.dp)))
    }
}

@Composable
private fun ColumnScope.CompPage(e: EqState, act: EqActions, short: Boolean) {
    val c = e.squeeze
    Knobs("Compressor", c.on, { act.squeeze(c.copy(on = it)) }, short, listOf(
        { k ->
            Threshold.Knob("Threshold", c.threshold, { act.squeeze(c.copy(threshold = it)) }, act, k, modifier = Modifier.weight(1f))
            Ratio.Knob("Ratio", c.ratio, { act.squeeze(c.copy(ratio = it)) }, act, k, modifier = Modifier.weight(1f))
            Gain.Knob("Gain", c.gain, { act.squeeze(c.copy(gain = it)) }, act, k, modifier = Modifier.weight(1f))
        },
        { k ->
            Attack.Knob("Attack", c.attack, { act.squeeze(c.copy(attack = it)) }, act, k, modifier = Modifier.weight(1f))
            Release.Knob("Release", c.release, { act.squeeze(c.copy(release = it)) }, act, k, modifier = Modifier.weight(1f))
            CompHz.Knob("Frequency", c.hz, { act.squeeze(c.copy(hz = it)) }, act, k, modifier = Modifier.weight(1f))
        }),
    ) { k ->
        Knee.Knob("Knee", c.knee, { act.squeeze(c.copy(knee = it)) }, act, k, DarkSkin.accent, Modifier.weight(1f))
        Gate.Knob("Noise gate", c.gate, { act.squeeze(c.copy(gate = it)) }, act, k, DarkSkin.accent, Modifier.weight(1f))
        Expand.Knob("Expand", c.expand, { act.squeeze(c.copy(expand = it)) }, act, k, DarkSkin.accent, Modifier.weight(1f))
    }
}

@Composable
private fun ColumnScope.AppsTab(e: EqState, act: EqActions) {
    TitleRow("Apps", back = null)
    Glass(Modifier.weight(1f).fillMaxWidth()) {
        LazyColumn(Modifier.fillMaxSize()) {
            item { MenuRow("Everything", if (e.everything) "The equalizer works on all the sound this phone plays" else "Off. It works only on the apps you turn on below.", { Toggle(e.everything, "Everything", act::everything) }) { act.everything(!e.everything) } }
            if (!e.everything && !e.canPick) item { MenuRow("Some apps need a permission", "Apps that do not announce themselves can only be picked after a one-time setup. Tap to see how.") { act.permission() } }
            if (!e.everything) items(e.apps, { it.id }) { a ->
                val s = LocalSkin.current
                Row(Modifier.fillMaxWidth().ruled().clickable(role = Role.Button) { act.appPage(a.id) }.padding(start = 14.dp, end = 8.dp, top = 8.dp, bottom = 8.dp), verticalAlignment = Alignment.CenterVertically) {
                    Box(Modifier.size(42.dp).clip(RoundedCornerShape(10.dp)).background(s.line), Alignment.Center) {
                        if (a.icon != null) Image(a.icon, null, Modifier.fillMaxSize()) else Txt(a.name.take(1), display(18, s.text))
                    }
                    Column(Modifier.weight(1f).padding(horizontal = 12.dp)) {
                        Txt(a.name, body(16, s.text, FontWeight.SemiBold))
                        Txt(a.seen, body(13, if (a.playing) s.good else s.soft))
                    }
                    Toggle(a.on, a.name, { act.app(a.id, it) })
                }
            }
        }
    }
    if (!e.everything) Push("Find more apps", act::moreApps, Modifier.fillMaxWidth().padding(top = 10.u).height(max(160.u, 48.dp)))
}

@Composable
private fun ColumnScope.PresetsTab(e: EqState, act: EqActions) {
    TitleRow("Presets", back = null)
    Glass(Modifier.weight(1f).fillMaxWidth()) {
        val s = LocalSkin.current
        LazyColumn(Modifier.fillMaxSize()) {
            listOf("Yours" to e.presets.filter { it.mine }, "Built in" to e.presets.filter { !it.mine }).filter { it.second.isNotEmpty() }.forEach { (title, rows) ->
                item { Txt(title, body(13, s.soft, FontWeight.SemiBold), Modifier.padding(start = 14.dp, top = 10.dp, bottom = 4.dp)) }
                items(rows, { it.name }) { p ->
                    val on = p.name == e.preset
                    Row(Modifier.fillMaxWidth().background(if (on) s.meter.copy(alpha = .5f) else Color.Transparent).ruled().clickable(role = Role.Button) { act.preset(p.name) }
                        .semantics { selected = on }.padding(start = 12.dp, top = 6.dp, bottom = 6.dp), verticalAlignment = Alignment.CenterVertically) {
                        val path = remember { Path() }
                        val curve = remember(p) { p.curve() }
                        Canvas(Modifier.size(70.dp, 36.dp)) {
                            drawLine(s.edge, Offset(0f, size.height / 2), Offset(size.width, size.height / 2), 1f)
                            line(curve, path) { size.height / 2 - (it / 15f * size.height / 2).coerceIn(-size.height * .46f, size.height * .46f) }
                            if (curve.size > 1) drawPath(path, if (on) s.warm else s.soft, style = androidx.compose.ui.graphics.drawscope.Stroke(2.dp.toPx()))
                        }
                        Column(Modifier.weight(1f).padding(horizontal = 12.dp)) {
                            Txt(p.name, body(16, if (on) s.warm else s.text, FontWeight.SemiBold))
                            if (p.goesWith.isNotEmpty()) Txt("Loads with ${p.goesWith}", body(13, s.soft))
                        }
                        IconButton(Icons.more, "Menu for ${p.name}", s.soft, { act.presetMenu(p.name) }, size = 18.dp)
                    }
                }
            }
        }
    }
    Row(Modifier.padding(top = 10.u), Arrangement.spacedBy(8.u)) {
        val h = Modifier.weight(1f).height(max(160.u, 48.dp))
        Push("Save this sound", act::save, h, Look.Filled)
        Push("Bring in a file", act::bringIn, h)
    }
}
