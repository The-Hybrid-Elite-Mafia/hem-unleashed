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
data class PresetRow(val name: String, val mine: Boolean, val goesWith: String = "", val curve: FloatArray = FloatArray(0))

@Immutable
data class EqState(
    val on: Boolean = true,
    /** Name of the app we sit on, or empty when it is everything the phone plays. */
    val target: String = "", val working: Boolean = false, val output: String = "",
    val tab: Tab = Tab.Eq, val page: EqPage = EqPage.Eq,
    val sound: Sound = Sound(), val curve: FloatArray = FloatArray(0),
    /** What the phone is playing now, 0 to 1, spread by pitch like the curve. Empty when the phone gives none. */
    val spectrum: FloatArray = FloatArray(0),
    val preset: String = "", val changed: Boolean = false, val limiter: Boolean = true, val balance: Double = 0.0, val squeeze: Squeeze = Squeeze(),
    val locked: Set<Int> = emptySet(),
    /** True once the one-time permission is given, so single apps can be picked. */
    val canPick: Boolean = false, val apps: List<AppRow> = emptyList(), val presets: List<PresetRow> = emptyList(),
)

interface EqActions {
    fun power(on: Boolean) {}
    fun tab(t: Tab) {}
    fun page(p: EqPage) {}
    fun sound(s: Sound) {}
    fun squeeze(s: Squeeze) {}
    fun balance(v: Double) {}
    fun limiter(on: Boolean) {}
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
}

val BandColors = listOf(
    Color(0xFFFF9A2E), Color(0xFFFFD23F), Color(0xFF3EDC78), Color(0xFF00E5F2), Color(0xFFB388FF), Color(0xFFFF6FAE), Color(0xFF6EA8FF), Color(0xFFC4E84A),
)

/** Every main screen has the same head and foot. */
@Composable
fun Main(e: EqState, act: EqActions, menu: @Composable ColumnScope.() -> Unit = {}) {
    val s = LocalSkin.current
    Column(Modifier.fillMaxSize().background(s.page).statusBarsPadding()) {
        Row(Modifier.fillMaxWidth().padding(start = 20.dp, end = 14.dp, top = 8.dp), verticalAlignment = Alignment.CenterVertically) {
            Txt("HEM UNLEASHED", display(18, s.text, FontWeight.ExtraBold))
            Txt("EQ", display(18, s.warm, FontWeight.ExtraBold), Modifier.padding(start = 5.dp).weight(1f))
            Txt(if (e.on) "On" else "Off", body(14, s.text, FontWeight.SemiBold))
            Toggle(e.on, "Equalizer", act::power, Modifier.padding(start = 6.dp), s.warm)
        }
        Column(Modifier.weight(1f).fillMaxWidth()) {
            when (e.tab) {
                Tab.Eq -> EqTab(e, act)
                Tab.Apps -> AppsTab(e, act)
                Tab.Presets -> PresetsTab(e, act)
                Tab.Menu -> menu()
            }
        }
        Column(Modifier.fillMaxWidth().background(s.bar).navigationBarsPadding()) {
            Box(Modifier.fillMaxWidth().height(1.dp).background(s.line))
            Row(Modifier.fillMaxWidth().height(60.dp).padding(horizontal = 10.dp)) {
                Tab.entries.forEach { t -> Cell({ act.tab(t) }) { Txt(t.title, body(14, if (t == e.tab) s.warm else s.text, FontWeight.SemiBold)) } }
            }
        }
    }
}

@Composable
private fun Card(modifier: Modifier = Modifier, content: @Composable ColumnScope.() -> Unit) {
    val s = LocalSkin.current
    val shape = RoundedCornerShape(12.dp)
    Column(modifier.fillMaxWidth().clip(shape).background(s.panel).border(1.dp, s.line, shape), content = content)
}

@Composable
private fun ColumnScope.EqTab(e: EqState, act: EqActions) {
    val s = LocalSkin.current
    Card(Modifier.padding(horizontal = 20.dp, vertical = 4.dp).clickable(role = Role.Button) { act.tab(Tab.Apps) }) {
        Row(Modifier.heightIn(min = 48.dp).padding(horizontal = 14.dp), verticalAlignment = Alignment.CenterVertically) {
            Box(Modifier.size(9.dp).background(if (e.working && e.on) s.good else s.idle, CircleShape))
            Txt(if (!e.on) "Turned off" else if (!e.working) "Waiting for sound" else "Working on ", body(15, s.text), Modifier.padding(start = 12.dp))
            Txt(if (e.on && e.working) e.target.ifEmpty { "everything" } else "", body(15, s.text, FontWeight.Bold), Modifier.weight(1f))
            Txt(e.output, body(14, s.soft))
        }
    }
    Row(Modifier.fillMaxWidth().padding(horizontal = 20.dp, vertical = 8.dp).height(48.dp).clip(RoundedCornerShape(12.dp)).background(s.bar).border(1.dp, s.line, RoundedCornerShape(12.dp))) {
        EqPage.entries.forEach { t ->
            val on = t == e.page
            Box(Modifier.weight(1f).fillMaxHeight().clip(RoundedCornerShape(11.dp)).background(if (on) s.warm else Color.Transparent)
                .clickable(role = Role.Tab) { act.page(t) }.semantics { selected = on }, Alignment.Center) { Txt(t.title, body(14, if (on) s.onAccent else s.text, FontWeight.SemiBold)) }
        }
    }
    when (e.page) {
        EqPage.Eq -> EqPageView(e, act)
        EqPage.Tone -> TonePage(e, act)
        EqPage.Comp -> CompPage(e, act)
    }
}

@Composable
private fun ColumnScope.EqPageView(e: EqState, act: EqActions) = Column(Modifier.weight(1f).padding(horizontal = 20.dp)) {
    val s = LocalSkin.current
    val x = e.sound
    BoxWithConstraints(Modifier.weight(1f)) {
        // On a very small phone the sliders keep a usable size and this part scrolls.
        val tall = max(maxHeight, 390.dp)
        Column(Modifier.verticalScroll(rememberScrollState(), enabled = tall > maxHeight).height(tall)) {
            Curve(e, Modifier.fillMaxWidth().padding(top = 4.dp).height(min(150.dp, tall * .3f)))
            if (x.parametric) Bands(e, act, Modifier.weight(1f)) else Sliders(e, act, Modifier.weight(1f))
        }
    }
    Row(verticalAlignment = Alignment.CenterVertically) {
        Txt("Preamp", body(14, s.text, FontWeight.SemiBold))
        Slide("Preamp", ((x.preamp + 24) / 48).toFloat(), { act.sound(x.copy(preamp = round((it * 48 - 24) * 2.0) / 2)) }, Modifier.weight(1f).padding(horizontal = 8.dp), .5f, s.warm)
        Box(Modifier.width(64.dp).heightIn(min = 48.dp).clickable { act.type("Preamp in dB", x.preamp) { act.sound(x.copy(preamp = it.coerceIn(-24.0, 24.0))) } }, Alignment.CenterEnd) {
            Txt("${signed(x.preamp.toFloat(), 1)} dB", body(14, s.text, FontWeight.SemiBold))
        }
        IconButton(Icons.more, "Equalizer menu", s.soft, act::eqMenu, Modifier.offset(x = 10.dp), box = 40.dp, size = 20.dp)
    }
    val wide = androidx.compose.ui.platform.LocalConfiguration.current.screenWidthDp >= 380
    Row(Modifier.padding(top = 4.dp, bottom = 14.dp), horizontalArrangement = Arrangement.spacedBy(8.dp)) {
        Push(e.preset.ifEmpty { "Presets" } + if (e.changed) " *" else "", { act.tab(Tab.Presets) }, Modifier.weight(1.45f))
        if (x.parametric) Push(if (wide) "Add band" else "Add", { act.sound(x.copy(bands = x.bands + Band())) }, Modifier.weight(if (wide) 1.25f else .8f), Look.Filled, s.warm)
        Push("Save", act::save, Modifier.weight(.9f))
        Push("Limit", { act.limiter(!e.limiter) }, Modifier.weight(.9f).semantics { stateDescription = if (e.limiter) "On" else "Off" }, if (e.limiter) Look.Chosen else Look.Plain, s.warm)
    }
}

/** What is playing now behind the real curve of everything that is on. */
@Composable
fun Curve(e: EqState, modifier: Modifier, range: Float = 15f) {
    val s = LocalSkin.current
    val shape = RoundedCornerShape(12.dp)
    val path = remember { Path() }
    Canvas(modifier.clip(shape).background(s.well).border(1.dp, s.edge, shape).semantics { contentDescription = "Equalizer curve" }) {
        val h = size.height
        fun y(db: Float) = h / 2 - (db / range * h / 2 * .92f).coerceIn(-h / 2 * .97f, h / 2 * .97f)
        val n = e.spectrum.size
        val w = size.width / max(1, n)
        for (i in 0 until n) {
            val v = e.spectrum[i].coerceIn(0f, 1f) * h * .9f
            drawRect(s.meter, Offset(i * w + w * .12f, h - v), Size(w * .76f, v))
        }
        for (d in listOf(-10f, -5f, 5f, 10f)) drawLine(s.edge, Offset(0f, y(d)), Offset(size.width, y(d)), 1f)
        drawLine(s.soft, Offset(0f, y(0f)), Offset(size.width, y(0f)), 1.5f)
        line(e.curve, path, { y(it) })
        if (e.curve.size > 1) {
            val c = if (e.on) s.warm else s.idle
            drawPath(path, c, style = androidx.compose.ui.graphics.drawscope.Stroke(3.dp.toPx(), join = StrokeJoin.Round))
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

private fun androidx.compose.ui.graphics.drawscope.DrawScope.line(v: FloatArray, path: Path, y: (Float) -> Float) {
    path.rewind()
    v.forEachIndexed { i, d -> val x = size.width * i / (v.size - 1); if (i == 0) path.moveTo(x, y(d)) else path.lineTo(x, y(d)) }
}

@Composable
private fun Sliders(e: EqState, act: EqActions, modifier: Modifier) = BoxWithConstraints(modifier.padding(top = 12.dp)) {
    val x = e.sound
    val each = max(35.dp, maxWidth / max(1, x.sliders.size))
    Row(Modifier.fillMaxHeight().horizontalScroll(rememberScrollState(), enabled = each * x.sliders.size > maxWidth + 1.dp)) {
        x.sliders.forEachIndexed { i, (f, g) ->
            Fader(hz(f), signed(g.toFloat(), if (g % 1.0 == 0.0) 0 else 1), g.toFloat(), 15f, .5f,
                { v -> act.sound(x.copy(sliders = x.sliders.mapIndexed { k, o -> if (k == i) f to round(v * 2.0) / 2 else o })) }, Modifier.width(each).fillMaxHeight())
        }
    }
}

@Composable
private fun Bands(e: EqState, act: EqActions, modifier: Modifier) = LazyRow(modifier.padding(top = 12.dp), horizontalArrangement = Arrangement.spacedBy(10.dp)) {
    val x = e.sound
    itemsIndexed(x.bands) { i, b ->
        val s = LocalSkin.current
        val c = if (b.on) BandColors[i % BandColors.size] else s.idle
        fun set(n: Band) { if (i !in e.locked) act.sound(x.copy(bands = x.bands.mapIndexed { k, o -> if (k == i) n else o })) }
        Column(Modifier.width(170.dp).fillMaxHeight().clip(RoundedCornerShape(12.dp)).background(c).padding(top = 4.dp).background(s.panel).padding(horizontal = 10.dp), horizontalAlignment = Alignment.CenterHorizontally) {
            Row(Modifier.fillMaxWidth(), verticalAlignment = Alignment.CenterVertically) {
                Box(Modifier.weight(1f).heightIn(min = 44.dp).clickable { act.bandShape(i) }, Alignment.CenterStart) { Txt("${i + 1}. ${Shapes[b.shape]}", body(15, s.text, FontWeight.SemiBold)) }
                if (i in e.locked) Icon(Icons.lock, s.soft, 16.dp)
                Box(Modifier.heightIn(min = 44.dp).clickable { act.bandSide(i) }.padding(horizontal = 6.dp), Alignment.Center) { Txt(Sides[b.side], body(13, s.soft, FontWeight.SemiBold)) }
                IconButton(Icons.more, "Menu for band ${i + 1}", s.soft, { act.bandMenu(i) }, box = 32.dp, size = 18.dp)
            }
            Row(Modifier.weight(1f), horizontalArrangement = Arrangement.spacedBy(12.dp), verticalAlignment = Alignment.CenterVertically) {
                Fader("Gain", signed(b.db.toFloat(), 1), b.db.toFloat(), 15f, .5f, { set(b.copy(db = round(it * 10.0) / 10)) }, Modifier.width(58.dp).fillMaxHeight().padding(bottom = 10.dp).alpha(if (b.hasGain) 1f else .3f), c)
                BoxWithConstraints(Modifier.fillMaxHeight()) {
                    val knob = min(58.dp, (maxHeight - 100.dp) / 2)
                    Column(Modifier.fillMaxHeight(), Arrangement.SpaceEvenly) {
                        Freq.Knob("Freq", b.hz, { set(b.copy(hz = it)) }, act, knob, c)
                        Width.Knob("Q", b.q, { set(b.copy(q = it)) }, act, knob, c)
                    }
                }
            }
        }
    }
}

/** What a knob covers and how it is written. */
class Dial(private val least: Double, private val most: Double, private val start: Double, private val log: Boolean = false, private val unit: String = "", private val shown: (Double) -> String) {
    fun turn(v: Double) = (if (log) ln(v / least) / ln(most / least) else (v - least) / (most - least)).toFloat().coerceIn(0f, 1f)
    fun value(t: Float) = if (log) least * (most / least).pow(t.toDouble()) else least + t * (most - least)

    @Composable
    fun Knob(name: String, v: Double, set: (Double) -> Unit, act: EqActions, size: Dp = 76.dp, tint: Color = LocalSkin.current.warm, modifier: Modifier = Modifier) =
        Knob(name, shown(v), turn(v), { set(value(it)) }, modifier, size, if (least < 0 && most > 0) turn(0.0) else 0f, tint, { set(start) },
            { act.type(name + if (unit.isEmpty()) "" else " in $unit", v) { set(it.coerceIn(least, most)) } })
}
private fun f(p: String, v: Double) = p.format(java.util.Locale.US, v)
private val db = { v: Double -> "${signed(v.toFloat(), 1)} dB" }
private val pitch = { v: Double -> if (v < 1000) "${v.roundToInt()} Hz" else f("%.1f kHz", v / 1000) }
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

@Composable
private fun Group(title: String, on: Boolean?, flip: (Boolean) -> Unit, content: @Composable ColumnScope.() -> Unit) = Card(Modifier.padding(bottom = 12.dp)) {
    val s = LocalSkin.current
    Row(Modifier.fillMaxWidth().heightIn(min = 52.dp).padding(start = 16.dp, end = 8.dp, top = 4.dp), verticalAlignment = Alignment.CenterVertically) {
        Txt(title, display(20, s.text), Modifier.weight(1f))
        if (on != null) Toggle(on, title, flip, tint = s.warm)
    }
    Column(Modifier.padding(horizontal = 8.dp).padding(bottom = 14.dp), Arrangement.spacedBy(12.dp), content = content)
}

@Composable
private fun Three(content: @Composable RowScope.() -> Unit) = Row(Modifier.fillMaxWidth(), Arrangement.SpaceEvenly, content = content)

@Composable
private fun ColumnScope.TonePage(e: EqState, act: EqActions) = Column(Modifier.weight(1f).verticalScroll(rememberScrollState()).padding(horizontal = 20.dp).padding(top = 4.dp)) {
    val s = LocalSkin.current
    val x = e.sound
    Curve(e, Modifier.fillMaxWidth().height(110.dp))
    Spacer(Modifier.height(12.dp))
    Group("Bass and treble", x.toneOn, { act.sound(x.copy(toneOn = it)) }) {
        Three {
            Bass.Knob("Bass", x.bass, { act.sound(x.copy(bass = it)) }, act)
            BassHz.Knob("Bass point", x.bassHz, { act.sound(x.copy(bassHz = it)) }, act)
            BassQ.Knob("Bass width", x.bassQ, { act.sound(x.copy(bassQ = it)) }, act)
        }
        Three {
            Treble.Knob("Treble", x.treble, { act.sound(x.copy(treble = it)) }, act)
            TrebleHz.Knob("Treble point", x.trebleHz, { act.sound(x.copy(trebleHz = it)) }, act)
            TrebleQ.Knob("Treble width", x.trebleQ, { act.sound(x.copy(trebleQ = it)) }, act)
        }
    }
    Group("Balance", null, {}) {
        Row(Modifier.padding(horizontal = 8.dp), verticalAlignment = Alignment.CenterVertically) {
            Txt("L", body(14, s.soft, FontWeight.SemiBold))
            Slide("Balance", ((e.balance + 1) / 2).toFloat(), { v -> act.balance((v * 2.0 - 1).let { if (abs(it) < .04) 0.0 else it }) }, Modifier.weight(1f).padding(horizontal = 6.dp), .5f, s.warm)
            Txt("R", body(14, s.soft, FontWeight.SemiBold))
            Txt(if (e.balance == 0.0) "Center" else "${(abs(e.balance) * 100).roundToInt()}% ${if (e.balance < 0) "left" else "right"}", body(14, s.text, FontWeight.SemiBold), Modifier.padding(start = 12.dp).width(76.dp))
        }
    }
}

@Composable
private fun ColumnScope.CompPage(e: EqState, act: EqActions) = Column(Modifier.weight(1f).verticalScroll(rememberScrollState()).padding(horizontal = 20.dp).padding(top = 4.dp)) {
    val c = e.squeeze
    Group("Compressor", c.on, { act.squeeze(c.copy(on = it)) }) {
        Three {
            Threshold.Knob("Threshold", c.threshold, { act.squeeze(c.copy(threshold = it)) }, act)
            Ratio.Knob("Ratio", c.ratio, { act.squeeze(c.copy(ratio = it)) }, act)
            Gain.Knob("Gain", c.gain, { act.squeeze(c.copy(gain = it)) }, act)
        }
        Three {
            Attack.Knob("Attack", c.attack, { act.squeeze(c.copy(attack = it)) }, act)
            Release.Knob("Release", c.release, { act.squeeze(c.copy(release = it)) }, act)
            CompHz.Knob("Frequency", c.hz, { act.squeeze(c.copy(hz = it)) }, act)
        }
    }
    Group("More", null, {}) {
        Three {
            Knee.Knob("Knee", c.knee, { act.squeeze(c.copy(knee = it)) }, act)
            Gate.Knob("Noise gate", c.gate, { act.squeeze(c.copy(gate = it)) }, act)
            Expand.Knob("Expand ratio", c.expand, { act.squeeze(c.copy(expand = it)) }, act)
        }
    }
}

@Composable
private fun Title(title: String, words: String) = Column(Modifier.padding(horizontal = 20.dp).padding(top = 2.dp, bottom = 10.dp)) {
    val s = LocalSkin.current
    Txt(title, display(30, s.text))
    Txt(words, body(14, s.soft), Modifier.padding(top = 2.dp), 3)
}

@Composable
private fun AppsTab(e: EqState, act: EqActions) {
    val s = LocalSkin.current
    Title("Apps", if (e.canPick) "Pick which apps the equalizer works on. Tap one for its own settings." else "Right now the equalizer works on everything your phone plays.")
    LazyColumn(Modifier.fillMaxSize().padding(horizontal = 20.dp)) {
        if (!e.canPick) item {
            Card(Modifier.padding(bottom = 12.dp)) {
                Column(Modifier.padding(16.dp), Arrangement.spacedBy(12.dp)) {
                    Txt("Want it on some apps only? Your phone needs a one-time permission for that.", body(15, s.text), lines = 4)
                    Push("Set it up", act::permission, Modifier.fillMaxWidth(), Look.Filled, s.warm)
                }
            }
        }
        if (e.apps.isNotEmpty()) item {
            Card {
                e.apps.forEachIndexed { i, a ->
                    if (i > 0) Box(Modifier.fillMaxWidth().height(1.dp).background(s.line))
                    Row(Modifier.fillMaxWidth().clickable(enabled = e.canPick, role = Role.Button) { act.appPage(a.id) }.padding(start = 16.dp, end = 8.dp, top = 10.dp, bottom = 10.dp), verticalAlignment = Alignment.CenterVertically) {
                        Box(Modifier.size(42.dp).clip(RoundedCornerShape(10.dp)).background(s.line), Alignment.Center) {
                            if (a.icon != null) Image(a.icon, null, Modifier.fillMaxSize()) else Txt(a.name.take(1), display(18, s.text))
                        }
                        Column(Modifier.weight(1f).padding(horizontal = 14.dp)) {
                            Txt(a.name, body(16, s.text, FontWeight.SemiBold))
                            Txt(a.seen, body(13, if (a.playing) s.good else s.soft))
                        }
                        if (e.canPick) Toggle(a.on, a.name, { act.app(a.id, it) }, tint = s.warm)
                    }
                }
            }
        }
        if (e.canPick) item { Push("Find more apps", act::moreApps, Modifier.fillMaxWidth().padding(vertical = 14.dp), Look.Plain) }
    }
}

@Composable
private fun ColumnScope.PresetsTab(e: EqState, act: EqActions) {
    val s = LocalSkin.current
    Title("Presets", "Tap one to hear it.")
    LazyColumn(Modifier.weight(1f).padding(horizontal = 20.dp)) {
        val groups = listOf("Yours" to e.presets.filter { it.mine }, "Built in" to e.presets.filter { !it.mine })
        groups.filter { it.second.isNotEmpty() }.forEach { (title, rows) ->
            item { Txt(title, body(13, s.soft, FontWeight.SemiBold), Modifier.padding(top = 4.dp, bottom = 6.dp)) }
            items(rows) { p ->
                val on = p.name == e.preset
                val shape = RoundedCornerShape(12.dp)
                Row(Modifier.fillMaxWidth().padding(bottom = 8.dp).clip(shape).background(s.panel).border(1.dp, if (on) s.warm else s.line, shape).clickable(role = Role.Button) { act.preset(p.name) }
                    .semantics { selected = on }.padding(start = 12.dp, end = 4.dp, top = 9.dp, bottom = 9.dp), verticalAlignment = Alignment.CenterVertically) {
                    val path = remember { Path() }
                    val round = RoundedCornerShape(8.dp)
                    Canvas(Modifier.size(76.dp, 38.dp).clip(round).background(s.well).border(1.dp, s.line, round)) {
                        drawLine(s.edge, Offset(0f, size.height / 2), Offset(size.width, size.height / 2), 1f)
                        line(p.curve, path) { size.height / 2 - (it / 15f * size.height / 2).coerceIn(-size.height * .46f, size.height * .46f) }
                        if (p.curve.size > 1) drawPath(path, if (on) s.warm else s.soft, style = androidx.compose.ui.graphics.drawscope.Stroke(2.dp.toPx()))
                    }
                    Column(Modifier.weight(1f).padding(horizontal = 14.dp)) {
                        Txt(p.name, body(16, if (on) s.warm else s.text, FontWeight.SemiBold))
                        if (p.goesWith.isNotEmpty()) Txt("Used with ${p.goesWith}", body(13, s.soft))
                    }
                    IconButton(Icons.more, "Menu for ${p.name}", s.soft, { act.presetMenu(p.name) }, size = 18.dp, box = 44.dp)
                }
            }
        }
    }
    Row(Modifier.padding(horizontal = 20.dp, vertical = 12.dp), Arrangement.spacedBy(8.dp)) {
        Push("Save this sound", act::save, Modifier.weight(1f), Look.Filled, s.warm)
        Push("Bring in a file", act::bringIn, Modifier.weight(1f))
    }
}
