// HEM Unleashed. Copyright (C) 2026 Hybrid Elite Mafia. GPL-3.0-or-later.
package com.hybridelitemafia.unleashed.player

import androidx.compose.foundation.*
import androidx.compose.foundation.layout.*
import androidx.compose.runtime.*
import androidx.compose.ui.*
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.unit.dp
import com.hybridelitemafia.unleashed.player.ui.*
import kotlinx.coroutines.delay
import kotlin.math.*

/** Same order as `Knob` in session.h. */
enum class K {
    Power, EqOn, Parametric, Preamp, ToneOn, Bass, BassFreq, BassWidth, Treble, TrebleFreq, TrebleWidth,
    CompOn, CompThreshold, CompRatio, CompAttack, CompRelease, CompFreq, CompGain, CompKnee,
    Balance, Expand, Mono, ReverbOn, Damp, Filter, Fade, PreDelay, PreDelayMix, Size, Mix, Limiter,
    SliderOverlap, BandOverlap, SmoothEq, SmoothTone, Accurate, Block, HiResBlock, Sliders,
    SliderFreq, SliderGain, BandType, BandSide, BandOn, BandFreq, BandGain, BandWidth,
}
private val Shapes = listOf("Low pass", "High pass", "Band pass", "Peak", "Low shelf", "High shelf")
private val Sides = listOf("L+R", "Left", "Right")

/** Everything the equalizer is set to, read back from the engine. */
class Tone(u: Unpack) {
    val preset = u.s()
    val changed = u.flag()
    private val ns = u.i(); private val nb = u.i(); private val nk = u.i()
    private val v = DoubleArray(nk) { u.d() }
    val sliders = List(ns) { u.d() to u.d() }
    val bands = List(nb) { DoubleArray(6) { u.d() } }
    operator fun get(k: K) = v[k.ordinal]
    fun on(k: K) = v[k.ordinal] != 0.0
}

class EqModel(private val host: MainActivity, private val show: (Over) -> Unit) : EqActions {
    var tone by mutableStateOf<Tone?>(null); private set
    var page by mutableStateOf(EqPage.Eq)
    var curve by mutableStateOf(FloatArray(0)); private set
    var bars by mutableStateOf(FloatArray(0)); private set
    var limiting by mutableStateOf(false); private set
    var leftDb by mutableFloatStateOf(-120f); private set
    var rightDb by mutableFloatStateOf(-120f); private set
    var compDb by mutableFloatStateOf(0f); private set
    private val locked = mutableStateListOf<Int>()

    fun read() {
        tone = Tone(Native.ask(Do.Knobs))
        curve = Native.ask(Do.Curve, Pack().i(200)).floats()
    }
    suspend fun watch() {
        while (true) {
            val u = Native.ask(Do.Meters, Pack().i(64))
            leftDb = u.f(); rightDb = u.f(); u.f(); compDb = u.f()
            limiting = u.flag()
            bars = u.floats().also { b -> for (i in b.indices) b[i] = ((b[i] + 72) / 72).coerceIn(0f, 1f) }
            delay(33)
        }
    }
    fun turn(k: K, v: Double, at: Int = 0) { Native.ask(Do.Turn, Pack().i(k.ordinal).d(v).i(at)); read() }
    fun flip(k: K) = turn(k, if (tone!!.on(k)) 0.0 else 1.0)

    fun state(): EqState {
        val t = tone ?: return EqState()
        return EqState(t.on(K.Power), page, t.on(K.Parametric), t.sliders.map { it.first }, t.sliders.map { it.second.toFloat() },
            t.bands.mapIndexed { i, b -> BandView(Shapes[b[0].toInt()], Sides[b[1].toInt()], b[3], b[4].toFloat(), b[5].toFloat(), BandColors[i % BandColors.size], b[2] != 0.0, i in locked, b[0].toInt() in 3..5) },
            t[K.Preamp].toFloat(), t.preset.ifEmpty { "Presets" }, t.changed, curve, bars, t.on(K.Limiter), limiting)
    }

    override fun power(on: Boolean) = turn(K.Power, if (on) 1.0 else 0.0)
    override fun page(p: EqPage) { page = p }
    override fun slider(i: Int, db: Float) = turn(K.SliderGain, db.toDouble(), i)
    override fun preamp(db: Float) = turn(K.Preamp, db.toDouble())
    override fun limiter() = flip(K.Limiter)
    override fun addBand() { if (Native.ask(Do.AddBand).i() < 0) Core.message = "64 bands is the most" ; read() }
    override fun bandGain(i: Int, db: Float) { if (i !in locked) turn(K.BandGain, db.toDouble(), i) }
    override fun bandFreq(i: Int, turn: Float) { if (i !in locked) turn(K.BandFreq, 20 * 1200.0.pow(turn.toDouble()), i) }
    override fun bandWidth(i: Int, turn: Float) { if (i !in locked) turn(K.BandWidth, .1 * 120.0.pow(turn.toDouble()), i) }
    override fun bandShape(i: Int) = show(Over.Menu("Band ${i + 1} shape", choices = Shapes.mapIndexed { n, t -> Choice(t, on = tone!!.bands[i][0].toInt() == n) { turn(K.BandType, n.toDouble(), i) } }))
    override fun bandChannel(i: Int) = show(Over.Menu("Band ${i + 1} plays on", choices = listOf("Both sides", "Left", "Right").mapIndexed { n, t -> Choice(t, on = tone!!.bands[i][1].toInt() == n) { turn(K.BandSide, n.toDouble(), i) } }))
    override fun bandMenu(i: Int) {
        val on = tone!!.bands[i][2] != 0.0
        show(Over.Menu("Band ${i + 1}", choices = listOf(
            Choice(if (on) "Turn off" else "Turn on") { turn(K.BandOn, if (on) 0.0 else 1.0, i) },
            Choice(if (i in locked) "Unlock" else "Lock", "A locked band can not be moved by accident") { if (!locked.remove(i)) locked += i },
            Choice("Type the frequency") { typeValue(i, "Freq") }, Choice("Type the gain") { typeValue(i, "Gain") }, Choice("Type the width (Q)") { typeValue(i, "Q") },
            Choice("Remove", alarm = true) { Native.ask(Do.RemoveBand, Pack().i(i)); locked.clear(); read() })))
    }
    override fun typeValue(i: Int, what: String) {
        val t = tone!!
        val (k, v) = when (what) { "Freq" -> K.BandFreq to t.bands[i][3]; "Q" -> K.BandWidth to t.bands[i][5]; "Gain" -> K.BandGain to t.bands[i][4]; else -> K.Preamp to t[K.Preamp] }
        ask(when (what) { "Freq" -> "Frequency in Hz"; "Q" -> "Width (Q)"; "Gain" -> "Gain in dB"; else -> "Preamp in dB" }, v) { turn(k, it, maxOf(0, i)) }
    }
    fun ask(title: String, v: Double, done: (Double) -> Unit) = show(Over.Ask(title, "%.2f".format(java.util.Locale.US, v).trimEnd('0').trimEnd('.'), number = true, ok = "Set") { t, _ -> t.replace(',', '.').toDoubleOrNull()?.let(done) })

    /** With: 0 song, 1 device, 2 kind of output. A second tap takes it off again. */
    private fun goWith(preset: String) {
        fun has(w: Int, k: String) = Native.ask(Do.Assigned, Pack().i(w).s(k)).s()
        fun line(title: String, w: Int, k: String): Choice {
            val now = has(w, k)
            return Choice(title, if (now.isNotEmpty() && now != preset) "Uses $now now" else "", on = now == preset) { Native.ask(Do.Assign, Pack().i(w).s(k).s(if (now == preset) "" else preset)); read(); goWith(preset) }
        }
        val s = Core.song; val d = Core.device
        show(Over.Menu("Use $preset by itself for", "A song beats a device, a device beats a kind of output", buildList {
            if (s != null) add(line("This song: ${s.title}", 0, s.uri))
            if (d.id.isNotEmpty()) add(line("This device: ${d.name}", 1, d.id))
            Core.kindNames.forEachIndexed { i, n -> add(line("Everything on $n", 2, "$i")) }
        }))
    }

    override fun presets() {
        val u = Native.ask(Do.Presets)
        val builtIn = u.i()
        val names = u.list { s() }
        val mine = names.drop(builtIn)
        show(Over.Menu("Presets", choices = (mine + names.take(builtIn)).map { n -> Choice(n, if (n in mine) "Yours" else "", on = n == tone?.preset) { Native.ask(Do.LoadPreset, Pack().s(n)); read() } }))
    }
    override fun save() = show(Over.Ask("Save as", tone?.preset ?: "") { n, _ ->
        if (Native.ask(Do.SavePreset, Pack().s(n)).flag()) Core.message = "Saved as $n"
        else Core.message = if (n.isEmpty()) "A preset needs a name" else "That name belongs to a built-in preset. Pick another."
        read()
    })
    override fun menu() {
        val t = tone ?: return
        val u = Native.ask(Do.Presets); val b = u.i(); val mine = u.list { s() }.drop(b)
        show(Over.Menu("Equalizer", choices = buildList {
            add(Choice(if (t.on(K.Parametric)) "Use sliders" else "Use free bands") { flip(K.Parametric) })
            if (!t.on(K.Parametric)) add(Choice("Number of sliders", "Now ${t.sliders.size}. The shape is kept") {
                show(Over.Menu("Sliders", choices = listOf(5, 10, 12, 15, 16, 24, 31, 32).map { n -> Choice("$n", on = n == t.sliders.size) { turn(K.Sliders, n.toDouble()) } }))
            })
            add(Choice("Set everything flat") { if (t.on(K.Parametric)) t.bands.indices.forEach { turn(K.BandGain, 0.0, it) } else t.sliders.indices.forEach { turn(K.SliderGain, 0.0, it) }; turn(K.Preamp, 0.0) })
            add(Choice("Keep overlapping bands from getting too loud", on = t.on(K.SmoothEq)) { flip(K.SmoothEq) })
            add(Choice("Ease bass and treble near full volume", on = t.on(K.SmoothTone)) { flip(K.SmoothTone) })
            val name = t.preset
            if (name.isNotEmpty()) add(Choice("Use $name by itself for", "This song, this device, or a kind of output") { goWith(name) })
            if (name in mine) add(Choice("Rename $name") { show(Over.Ask("New name", name) { n, _ -> if (!Native.ask(Do.RenamePreset, Pack().s(name).s(n)).flag()) Core.message = "That name is taken"; read() }) })
            if (name.isNotEmpty()) add(Choice("Save $name as a file") { host.savePresets(name) })
            if (mine.size > 1) add(Choice("Save all my presets as a file") { host.savePresets("") })
            add(Choice("Open a preset file", "Also reads headphone corrections saved as text") { host.pickPresets() })
            if (mine.isNotEmpty()) add(Choice("Delete a preset") { show(Over.Menu("Delete which one?", choices = mine.map { n -> Choice(n, alarm = true) { Native.ask(Do.DropPreset, Pack().s(n)); read() } })) })
        }))
    }
}

private class Dial(val name: String, val k: K, val least: Double, val most: Double, val log: Boolean = false, val standard: Double = 0.0, val shown: (Double) -> String) {
    fun turn(v: Double) = (if (log) ln(v / least) / ln(most / least) else (v - least) / (most - least)).toFloat().coerceIn(0f, 1f)
    fun value(t: Float) = if (log) least * (most / least).pow(t.toDouble()) else least + t * (most - least)
}
private val db = { v: Double -> "%+.1f dB".format(v) }
private val pct = { v: Double -> "${(v * 100).roundToInt()}%" }
private val freq = { v: Double -> if (v < 1000) "${v.roundToInt()} Hz" else "%.1f kHz".format(v / 1000) }
private val ms = { v: Double -> if (v < 10) "%.1f ms".format(v) else "${v.roundToInt()} ms" }

@OptIn(ExperimentalLayoutApi::class)
@Composable
private fun Section(m: EqModel, title: String, on: K?, dials: List<Dial>, extra: @Composable () -> Unit = {}) {
    val s = LocalSkin.current
    val t = m.tone ?: return
    Column(Modifier.fillMaxWidth().padding(vertical = 6.dp)) {
        Row(Modifier.fillMaxWidth().heightIn(min = 48.dp), verticalAlignment = Alignment.CenterVertically) {
            Txt(title, body(16, s.text, FontWeight.SemiBold), Modifier.weight(1f))
            extra()
            if (on != null) Toggle(t.on(on), title, { m.flip(on) }, tint = s.warm)
        }
        FlowRow(Modifier.fillMaxWidth(), horizontalArrangement = Arrangement.SpaceEvenly, verticalArrangement = Arrangement.spacedBy(8.dp)) {
            dials.forEach { d ->
                val v = t[d.k]
                Knob(d.name, d.shown(v), d.turn(v), { m.turn(d.k, d.value(it)) }, Modifier.width(84.dp), from = if (d.least < 0 && d.most > 0) d.turn(0.0) else 0f,
                    onReset = { m.turn(d.k, d.standard) }, onType = { m.ask(d.name, v * (if (d.shown === pct) 100 else 1)) { x -> m.turn(d.k, x / (if (d.shown === pct) 100 else 1)) } })
            }
        }
    }
}

@Composable
fun TonePage(m: EqModel) = Column(Modifier.fillMaxSize().verticalScroll(rememberScrollState()).padding(horizontal = 20.dp)) {
    val s = LocalSkin.current
    Section(m, "Bass and treble", K.ToneOn, listOf(
        Dial("Bass", K.Bass, -22.5, 22.5, shown = db), Dial("Bass point", K.BassFreq, 20.0, 250.0, true, 90.0, freq), Dial("Bass width", K.BassWidth, .1, 2.0, false, .8) { "%.2f".format(it) },
        Dial("Treble", K.Treble, -15.0, 15.0, shown = db), Dial("Treble point", K.TrebleFreq, 5000.0, 15000.0, true, 10000.0, freq), Dial("Treble width", K.TrebleWidth, .1, 2.0, false, .6) { "%.2f".format(it) }))
    Section(m, "Compressor", K.CompOn, listOf(
        Dial("Threshold", K.CompThreshold, -80.0, 0.0, false, -24.0, db), Dial("Ratio", K.CompRatio, 1.0, 50.0, true, 4.0) { "%.1f : 1".format(it) }, Dial("Attack", K.CompAttack, 1.0, 500.0, true, 2.5, ms),
        Dial("Release", K.CompRelease, 1.0, 2000.0, true, 60.0, ms), Dial("Up to", K.CompFreq, 40.0, 20000.0, true, 20000.0, freq), Dial("Gain", K.CompGain, 0.0, 40.0, shown = db), Dial("Knee", K.CompKnee, 0.0, 24.0, false, 6.0, db))) {
        Txt("%.1f dB".format(m.compDb), body(14, if (m.compDb < -.1f) s.warm else s.soft), Modifier.padding(end = 10.dp))
    }
    Section(m, "Stereo", null, listOf(Dial("Balance", K.Balance, -1.0, 1.0) { if (abs(it) < .005) "Center" else (if (it < 0) "Left " else "Right ") + "${(abs(it) * 100).roundToInt()}%" }, Dial("Widen", K.Expand, 0.0, 1.0, shown = pct))) {
        Txt("Mono", body(14, s.soft), Modifier.padding(end = 6.dp))
        Toggle(m.tone?.on(K.Mono) == true, "Mono", { m.flip(K.Mono) }, tint = s.warm)
    }
}

@Composable
fun ReverbPage(m: EqModel, show: (Over) -> Unit) = Column(Modifier.fillMaxSize().verticalScroll(rememberScrollState()).padding(horizontal = 20.dp)) {
    Section(m, "Reverb", K.ReverbOn, listOf(
        Dial("Mix", K.Mix, 0.0, 1.0, false, .25, pct), Dial("Size", K.Size, 0.0, 1.0, false, .5, pct), Dial("Length", K.Fade, 0.0, 1.0, false, .45, pct), Dial("Damp", K.Damp, 0.0, 1.0, false, .4, pct),
        Dial("Darken", K.Filter, 0.0, 1.0, false, .2, pct), Dial("Pre-delay", K.PreDelay, 0.0, 1.0, false, .1) { "${(it * 250).roundToInt()} ms" }, Dial("Delay mix", K.PreDelayMix, 0.0, 1.0, false, 1.0, pct)))
    Push("Rooms", { show(Over.Menu("Rooms", choices = Native.ask(Do.Reverbs).list { s() }.map { n -> Choice(n) { Native.ask(Do.LoadReverb, Pack().s(n)); m.read() } })) }, Modifier.fillMaxWidth().padding(vertical = 14.dp))
}
