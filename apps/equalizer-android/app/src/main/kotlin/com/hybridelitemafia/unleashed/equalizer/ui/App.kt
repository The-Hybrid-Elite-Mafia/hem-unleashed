// HEM Unleashed. Copyright (C) 2026 Hybrid Elite Mafia. GPL-3.0-or-later.
package com.hybridelitemafia.unleashed.equalizer.ui

import android.content.Intent
import android.media.AudioManager
import android.text.format.DateUtils
import androidx.activity.compose.BackHandler
import androidx.compose.foundation.layout.*
import androidx.compose.foundation.lazy.*
import androidx.compose.runtime.*
import androidx.compose.ui.*
import androidx.compose.ui.graphics.*
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.text.input.TextFieldValue
import androidx.compose.ui.unit.*
import androidx.core.graphics.drawable.toBitmap
import com.hybridelitemafia.unleashed.equalizer.*
import kotlinx.coroutines.*
import kotlin.math.roundToInt

/** Pages that open over the four main ones. */
enum class Sub(val title: String) { FindApps("Find more apps"), Setup("One-time permission"), Phones("Headphones"), Sound("Sound"), Auto("Presets by themselves"), Look("Look"), Buttons("Headphones and buttons"), Help("Help"), About("About"),
    Visuals("Visuals"), Likes("My likes"), Kicked("Kicked out"), Wall("All the looks");
    /** Where Back goes. Null: the page under it. */
    val up: Sub? get() = when (this) { Likes, Kicked, Wall -> Visuals; else -> null }
}

class Screens(val host: MainActivity) : EqActions {
    var tab by mutableStateOf(Tab.Eq)
    var page by mutableStateOf(EqPage.Eq)
    var sub by mutableStateOf<Sub?>(null)
    var over by mutableStateOf<Over?>(null)
    private val x get() = Store.saved

    // ---- visuals
    /** On, in the window of the EQ page or over the whole phone. */
    var visuals by mutableStateOf(false)
    var full by mutableStateOf(false)
    private var fullOnly = false
    override fun quit() = menu("Close HEM EQ?", "The equalizer lets go of the sound and the app closes all the way. Your settings stay. It comes back when you open it.",
        Choice("Close it") { EqService.quit(host) }, Choice("Keep it running") { })
    /** What turns the music down right now, in words. */
    private fun quieter(): List<String> {
        val n = Store.now
        val pre = Native.curve(x.sound.pack(), DoubleArray(0))[0]
        val down = x.shape(null, if (if (n.kind == Kind.Bluetooth) x.spareBluetooth else x.spare) n.spareDb else 0.0).room.gain(pre)
        return listOfNotNull(if (x.squeeze.on) "The compressor is on. It turns loud music down a lot." else null,
            if (down < -.5) "Your preset turns everything down ${"%.0f".format(-down)} dB to make room for its boosts." else null)
    }
    fun tooQuiet() {
        val why = quieter()
        if (why.isEmpty()) menu("Too quiet?", "Nothing here is set to turn the music down. If sliders are below the middle, those pitches are quieter. Also look if another equalizer is on, like the one in the player.", Choice("OK") { })
        else menu("Too quiet?", why.joinToString(" "), Choice("Make it louder", "Turns that off. Your curve stays. Big boosts can break up on loud songs.") { Store.louder(); host.say("Done.") }, Choice("Leave it") { })
    }
    override fun visuals() {
        if (visuals && page == EqPage.Eq) { visuals = false; return }
        if (!visuals) stage()
        page = EqPage.Eq
        openVisuals()
        if (!host.bars.allowed && !x.visualsAsked) { Store.change { it.copy(visualsAsked = true) }; letHear() }
    }
    private fun openVisuals() { fullOnly = x.visualsFull && !visuals; visuals = true; full = x.visualsFull }
    fun stage() = host.stage ?: Stage(host.applicationContext).also { it.mayHear = host.bars.allowed; host.stage = it }
    fun full(on: Boolean) { full = on; if (!on && fullOnly) visuals = false; fullOnly = false }
    fun letHear() = menu("Let the visuals hear the music?", "Android calls this the microphone. We only use it to see the music, never to record or listen to you.",
        Choice("Yes, move with the music") { host.askToHear() }, Choice("Not now", "They still run, just not with the music") { })
    fun groove(percent: Int) = Store.change { it.copy(visualsGroove = percent) }
    fun shine(percent: Int) = Store.change { it.copy(visualsShine = percent) }
    fun like() { val v = host.stage?.playing ?: return; Store.change { if (v.id in it.liked) it.copy(liked = it.liked - v.id) else it.copy(liked = it.liked + v.id, kicked = it.kicked - v.id) }; Store.flush() }
    fun nope() { val v = host.stage?.playing ?: return; Store.change { it.copy(kicked = it.kicked + v.id, liked = it.liked - v.id) }; Store.flush() }
    fun play(v: Version) { stage().play(v); sub = null; tab = Tab.Eq; page = EqPage.Eq; openVisuals(); if (!host.bars.allowed && !x.visualsAsked) { Store.change { it.copy(visualsAsked = true) }; letHear() } }

    fun menu(title: String, detail: String = "", vararg c: Choice?) { over = Over.Menu(title, detail, c.filterNotNull()) }
    fun ask(title: String, start: String = "", number: Boolean = false, ok: String = "Save", done: (String) -> Unit) { over = Over.Ask(title, start, number, ok) { a, _ -> if (a.isNotEmpty()) done(a) } }

    override fun power(on: Boolean) = Store.change { it.copy(on = on) }
    override fun tab(t: Tab) { sub = null; tab = t }
    override fun page(p: EqPage) { page = p }
    override fun sound(s: Sound) = Store.sound(s)
    override fun squeeze(s: Squeeze) = Store.change { it.copy(squeeze = s) }
    override fun balance(v: Double) = Store.change { it.copy(balance = v) }
    override fun limiter(on: Boolean) = Store.change { it.copy(limiter = on) }
    override fun volume(v: Int) = try { host.getSystemService(AudioManager::class.java).setStreamVolume(AudioManager.STREAM_MUSIC, v, 0) } catch (_: SecurityException) { host.say("Do Not Disturb is holding the volume.") }
    override fun type(title: String, now: Double, done: (Double) -> Unit) =
        ask(title, if (now == Math.rint(now)) "${now.toLong()}" else "%.2f".format(java.util.Locale.US, now), true, "Set") { t -> t.replace(',', '.').toDoubleOrNull()?.takeIf { it.isFinite() }?.let(done) ?: host.say("That is not a number.") }

    override fun save() {
        val own = x.presets.any { it.name == x.preset }
        menu("Save this sound", "",
            if (own) Choice("Save over ${x.preset}") { Store.save(x.preset); host.say("Saved.") } else null,
            Choice("Save as a new preset") { ask("Name of the preset", if (own || Native.builtIns.any { it.name == x.preset }) "" else x.preset) { n ->
                when {
                    Native.builtIns.any { it.name == n } -> host.say("A built-in preset has that name. Pick another.")
                    x.presets.any { it.name == n } -> menu("Replace $n?", "You already have a preset with that name", Choice("Keep the old one") { }, Choice("Replace it", alarm = true) { Store.save(n) })
                    else -> { Store.save(n); host.say("Saved.") }
                }
            } })
    }
    override fun reset() = menu("Reset the sound?", "Equalizer, tone, compressor and balance go back to nothing. Your presets stay.", Choice("Keep it") { }, Choice("Reset", alarm = true) { Store.reset() })

    override fun eqMenu() = menu("Equalizer", "",
        Choice(if (x.sound.parametric) "Use sliders" else "Use free bands", if (x.sound.parametric) "Each at a fixed pitch" else "Put each one anywhere, any shape") { Store.sound(x.sound.copy(parametric = !x.sound.parametric)) },
        if (!x.sound.parametric) Choice("Number of sliders", "${x.sound.sliders.size} now") { sliderMenu() } else null,
        Choice("Correct my headphones") { sub = Sub.Phones },
        Choice("Sound settings") { sub = Sub.Sound },
        Choice("Too quiet?", "See what turns the music down") { tooQuiet() },
        Choice("What is it doing?") { facts() },
        Choice("Reset", alarm = true) { reset() })
    fun sliderMenu() = menu("Number of sliders", "Your curve is kept", *listOf(5, 10, 12, 15, 16, 24, 31, 32).map { n -> Choice("$n", on = n == x.sound.sliders.size) { Store.sound(x.sound.withSliders(Native.layout(n))) } }.toTypedArray(),
        Choice("My own", "Pick how many, and the lowest and highest pitch") {
            ask("How many sliders, 5 to 32", "${x.sound.sliders.size}", true, "Next") { a -> ask("Lowest pitch in Hz, 20 to 200", "20", true, "Next") { b -> ask("Highest pitch in Hz, 10000 to 20000", "16000", true, "Set") { c ->
                val n = a.toDoubleOrNull(); val lo = b.toDoubleOrNull(); val hi = c.toDoubleOrNull()
                if (n == null || lo == null || hi == null) host.say("That is not a number.")
                else Store.sound(x.sound.withSliders(evenSpread(n.toInt().coerceIn(5, 32), lo.coerceIn(20.0, 200.0), hi.coerceIn(10000.0, 20000.0))))
            } } }
        })

    private fun band(i: Int, f: (Band) -> Band) = Store.sound(x.sound.copy(bands = x.sound.bands.mapIndexed { k, b -> if (k == i) f(b) else b }))
    override fun addBand() {
        if (x.sound.bands.size >= 64) return host.say("64 bands is the most.")
        Store.sound(x.sound.copy(parametric = true, bands = x.sound.bands + Band()))
    }
    override fun bandMenu(i: Int) {
        val b = x.sound.bands.getOrNull(i) ?: return
        val locked = i in x.locked
        menu("Band ${i + 1}", "",
            Choice(if (b.on) "Turn off" else "Turn on") { band(i) { it.copy(on = !it.on) } },
            Choice(if (locked) "Unlock" else "Lock", "A locked band can not be moved by accident") { Store.change { it.copy(locked = if (locked) it.locked - i else it.locked + i) } },
            if (!locked) Choice("Type its pitch", "${b.hz.roundToInt()} Hz") { type("Pitch in Hz", b.hz) { v -> band(i) { it.copy(hz = v.coerceIn(20.0, 24000.0)) } } } else null,
            if (!locked && b.hasGain) Choice("Type its gain", "${signed(b.db.toFloat(), 1)} dB") { type("Gain in dB", b.db) { v -> band(i) { it.copy(db = v.coerceIn(-15.0, 15.0)) } } } else null,
            Choice("Copy it") { if (x.sound.bands.size < 64) Store.sound(x.sound.copy(bands = x.sound.bands + b)) },
            Choice("Delete", alarm = true) { Store.change { s -> s.copy(locked = s.locked.filter { it != i }.map { if (it > i) it - 1 else it }.toSet()) }; Store.sound(x.sound.copy(bands = x.sound.bands.filterIndexed { k, _ -> k != i })) })
    }
    override fun bandShape(i: Int) { if (i !in x.locked) menu("Shape of band ${i + 1}", "", *Shapes.mapIndexed { k, n -> Choice(n, on = k == x.sound.bands.getOrNull(i)?.shape) { band(i) { it.copy(shape = k) } } }.toTypedArray()) }
    override fun bandSide(i: Int) { if (i !in x.locked) menu("Band ${i + 1} works on", "", *listOf("Both sides", "Left only", "Right only").mapIndexed { k, n -> Choice(n, on = k == x.sound.bands.getOrNull(i)?.side) { band(i) { it.copy(side = k) } } }.toTypedArray()) }

    // ---- apps
    override fun everything(on: Boolean) = Store.change { it.copy(everything = on) }
    override fun app(id: String, on: Boolean) = Store.change { s -> s.copy(apps = s.apps + (id to (s.apps[id] ?: AppChoice(EqService.label(host, id))).copy(on = on))) }
    override fun appPage(id: String) {
        val a = x.apps[id] ?: return
        menu(a.name, "", Choice(if (a.on) "Leave this app alone" else "Work on this app") { app(id, !a.on) },
            Choice("Its own preset", a.preset.ifEmpty { "None. It gets the main sound." }) {
                menu("Preset for ${a.name}", "", Choice("None, use the main sound", on = a.preset.isEmpty()) { Store.change { s -> s.copy(apps = s.apps + (id to a.copy(preset = ""))) } },
                    *Store.presets().map { p -> Choice(p.name, on = p.name == a.preset) { Store.change { s -> s.copy(apps = s.apps + (id to a.copy(preset = p.name))) } } }.toTypedArray())
            },
            Choice("Take it off this list", "It comes back when it plays again", alarm = true) { Store.change { it.copy(apps = it.apps - id) } })
    }
    override fun moreApps() { sub = Sub.FindApps }
    override fun permission() { sub = Sub.Setup }

    // ---- presets
    override fun preset(name: String) { Store.load(name) }
    override fun presetMenu(name: String) {
        val p = Store.find(name) ?: return
        val n = Store.now
        val device = "${n.kind.name} ${n.device}"
        menu(name, "",
            if (n.device.isNotEmpty()) Choice("Load it with ${n.device}", "By itself, whenever the sound goes there", x.forDevice[device] == name) { Store.change { s -> s.copy(forDevice = if (s.forDevice[device] == name) s.forDevice - device else s.forDevice + (device to name)) } } else null,
            Choice("Load it with ${n.kind.title}", "By itself, whatever the brand", x.forKind[n.kind] == name) { Store.change { s -> s.copy(forKind = if (s.forKind[n.kind] == name) s.forKind - n.kind else s.forKind + (n.kind to name)) } },
            Choice("Save to a file", "To share it, or to use it in the player") { host.writeFile("$name.hempreset", Native.save(listOf(p))) },
            Choice("Make a copy") { val c = generateSequence(2) { it + 1 }.map { "$name $it" }.first { Store.find(it) == null }; Store.change { it.copy(presets = it.presets + Preset(c, p.sound, true)) } },
            if (p.mine) Choice("Rename") { ask("New name", name) { t -> if (t != name && Store.find(t) != null) host.say("That name is taken.") else Store.rename(name, t) } } else null,
            if (p.mine) Choice("Delete", alarm = true) { menu("Delete $name?", "This can not be undone", Choice("Keep it") { }, Choice("Delete it", alarm = true) { Store.remove(name) }) } else null)
    }
    override fun bringIn() = host.readFile { file, bytes ->
        val found = Native.open(bytes, file.substringBeforeLast('.'))
        if (found.isNullOrEmpty()) host.say("That is not a preset file this app can read.")
        else { val names = Store.add(found); if (names.size == 1) Store.load(names[0]); host.say(if (names.size == 1) "${names[0]} is in." else "${names.size} presets are in.") }
    }

    // ---- facts, all read from the phone or the settings at that moment
    fun facts() { over = Over.Facts("What is it doing?") {
        val n = Store.now
        val s = Store.saved
        buildList {
            add("Equalizer" to if (!s.on) "Off" else if (!n.running) "Not running" else if (n.problem.isNotEmpty()) n.problem else if (!n.attached) "Waiting for a picked app to play" else if (n.taken) "On, and the phone took the curve" else "The phone did not take the curve")
            add("Works on" to if (s.everything) "Everything the phone plays" else n.apps.joinToString().ifEmpty { "Only picked apps. None is playing." })
            add("Sound now" to if (n.playing) "Something is playing" else "Nothing is playing")
            add("Goes to" to if (n.kind == Kind.Speaker || n.device.isEmpty()) n.kind.title.replaceFirstChar { it.uppercase() } else "${n.device} (${n.kind.title})")
            if (n.rate > 0) add("Phone mixes at" to "${n.rate} Hz")
            if (n.attached) add("Curve points" to "${n.points} on each side")
            add("Volume" to "${n.volume} of ${n.volumeMost}, ${"%.1f".format(n.spareDb)} dB under full")
            val pre = Native.curve(s.sound.pack(), DoubleArray(0))[0]
            val spare = if (if (n.kind == Kind.Bluetooth) s.spareBluetooth else s.spare) n.spareDb else 0.0
            add("Preset asks for" to "${signed(pre.toFloat(), 1)} dB")
            add("Really turned down" to "${signed(s.shape(null, spare).room.gain(pre).toFloat(), 1)} dB")
            add("Limiter" to if (s.limiter) "On, for loud stretches. Very short peaks can slip by." else "Off")
            add("Compressor" to if (s.squeeze.on) "On" else "Off")
            add("Special permission" to if (n.permission) "Given" else "Not given")
        }
    } }

    fun usePhone(p: Phone, sliders: Boolean) {
        val name = Store.add(listOf(Preset(p.name, Sound.unpack(Native.phonesUse(p.id, sliders)), true)))[0]
        val n = Store.now
        if (n.kind == Kind.Bluetooth || n.kind == Kind.Usb) Store.change { it.copy(forDevice = it.forDevice + ("${n.kind.name} ${n.device}" to name)) }
        Store.load(name)
        host.say("$name is on.")
    }
}

private val iconMemo = HashMap<String, ImageBitmap?>()
/** Loads off the drawing thread. */
@Composable
private fun appIcon(c: android.content.Context, id: String): ImageBitmap? = produceState(iconMemo[id], id) {
    if (id !in iconMemo) value = withContext(Dispatchers.IO) { try { c.packageManager.getApplicationIcon(id).toBitmap(128, 128).asImageBitmap() } catch (_: android.content.pm.PackageManager.NameNotFoundException) { null } }.also { iconMemo[id] = it }
}.value

private fun ago(t: Long): String = if (t == 0L) "Not heard yet" else if (System.currentTimeMillis() - t < 90_000) "Heard just now" else "Heard " + DateUtils.getRelativeTimeSpanString(t).toString().replaceFirstChar { it.lowercase() }

@Composable
fun App(host: MainActivity) {
    val x = host.screens
    val s = Store.saved
    val n = Store.now
    // Headphones the phone knows by name: offer their correction, once.
    var phones by remember { mutableIntStateOf(-1) }
    LaunchedEffect(Unit) { phones = withContext(Dispatchers.IO) { try { host.assets.open("headphones.bin").use { Native.phonesLoad(it.readBytes()) } } catch (_: java.io.IOException) { 0 } } }
    LaunchedEffect(n.device, phones) {
        val key = "${n.kind.name} ${n.device}"
        if (phones < 1 || !s.suggest || n.kind != Kind.Bluetooth && n.kind != Kind.Usb || key in s.asked || key in s.forDevice) return@LaunchedEffect
        val found = withContext(Dispatchers.Default) { Native.phones(n.device, true) }.distinctBy { it.name }.take(4)
        if (found.isEmpty() || x.over != null) return@LaunchedEffect
        Store.change { it.copy(asked = it.asked + key) }
        x.menu("Correct your ${n.device}?", "Evens out their sound, from public measurements", *found.map { p -> Choice(p.name, "Measured by ${p.by}") { x.usePhone(p, false) } }.toTypedArray(), Choice("No thanks") { })
    }
    // The line of the day. Looked at again now and then while the app is on the screen, so midnight changes it.
    val quote by produceState("", host.bars.showing) {
        val first = java.time.Instant.ofEpochMilli(host.packageManager.getPackageInfo(host.packageName, 0).firstInstallTime)
        while (host.bars.showing) { val zone = java.time.ZoneId.systemDefault(); value = Quotes.of(first.atZone(zone).toLocalDate(), java.time.LocalDate.now(zone)); delay(5000) }
    }
    val curve = remember(s.sound) { s.sound.picture() }
    val seeing = host.bars.showing && host.bars.allowed && x.tab == Tab.Eq && x.page != EqPage.Comp && x.sub == null && !x.full && !(x.visuals && x.page == EqPage.Eq)
    LaunchedEffect(seeing, n.playing) {
        if (!seeing || !n.playing) return@LaunchedEffect host.bars.close()
        var turn = 0
        while (true) withFrameNanos { if (turn++ % 2 == 0) host.bars.read(48) }
    }
    val icons = s.apps.keys.associateWith { appIcon(host, it) }
    val apps = remember(s.apps, icons, n.apps) {
        s.apps.entries.sortedByDescending { it.value.seen }.map { (id, a) -> AppRow(id, a.name, if (a.name in n.apps) "Playing now" else ago(a.seen), a.name in n.apps, a.on, icons[id]) }
    }
    val presets = remember(s.presets, s.forKind, s.forDevice, s.apps) { Store.presets().map { PresetRow(it.name, it.mine, Store.usedWith(it.name).joinToString(), it.sound) } }
    val e = EqState(on = s.on, target = n.apps.joinToString(), working = n.attached && n.playing, problem = n.problem, output = if (n.kind == Kind.Speaker) "Speaker" else n.device.ifEmpty { n.kind.title }, tab = x.tab, page = x.page, sound = s.sound, curve = curve,
        spectrum = { host.bars.levels }, canDraw = host.bars.allowed, preset = s.preset, changed = s.changed, limiter = s.limiter, balance = s.balance, squeeze = s.squeeze, locked = s.locked,
        everything = s.everything, canPick = n.permission, apps = apps, presets = presets, volume = n.volume, volumeMost = n.volumeMost, eqShown = s.eqShown, toneShown = s.toneShown, quote = if (s.quote) quote else "")

    BackHandler(!x.full && (x.sub != null || x.tab != Tab.Eq)) { if (x.sub != null) x.sub = x.sub?.up else x.tab = Tab.Eq }
    val show = host.stage?.takeIf { x.visuals }?.let { st -> Show(st, s.liked, host.bars.allowed, x::full, x::like, x::nope, x::letHear, { Store.change { it.copy(kicked = emptySet()) } }, s.visualsGroove, x::groove, s.visualsShine, x::shine) }
    ArmorFrame(over = {
        // Over the frame too: all of the phone.
        if (show != null && x.full) VisualsFull(show, x.over != null) { x.full(false) }
    }) {
        val sub = x.sub
        // While the whole phone is the picture there is no page under it, only pop-ups over it.
        CompositionLocalProvider(LocalShow provides show.takeIf { !x.full }) { if (!x.full) { if (sub == null) Main(e, x) { MenuTab(x) } else SubPage(sub, x, phones) } }
        x.over?.let { o -> Overlay(o) { if (x.over === o) x.over = null } }
    }
}

/** A row with a switch. */
@Composable
private fun Flip(title: String, detail: String, on: Boolean, set: (Boolean) -> Unit) = MenuRow(title, detail, { Toggle(on, title, set) }) { set(!on) }
/** A row that opens a list to pick from. */
@Composable
private fun <T> Choose(x: Screens, title: String, detail: String, now: T, all: List<Triple<T, String, String>>, set: (T) -> Unit) =
    MenuRow(title, detail, { Txt(all.first { it.first == now }.second, body(14, LocalSkin.current.warm, FontWeight.SemiBold)) }) { x.menu(title, detail, *all.map { (v, n, d) -> Choice(n, d, v == now) { set(v) } }.toTypedArray()) }
@Composable
private fun Words(t: String) = Txt(t, body(15, LocalSkin.current.text, line = 21.sp), Modifier.padding(horizontal = 20.dp, vertical = 8.dp), 60)
@Composable
private fun Head(t: String) = Txt(t, display(19, LocalSkin.current.warm), Modifier.padding(start = 20.dp, end = 20.dp, top = 16.dp, bottom = 2.dp), 2)

@Composable
fun MenuTab(x: Screens) = LazyColumn(Modifier.fillMaxSize()) {
    item { MenuRow("Too quiet?", "See what turns the music down, and turn that off") { x.tooQuiet() } }
    item { MenuRow("What is it doing?", "What the phone really does with the sound right now") { x.facts() } }
    item { MenuRow("Visuals", "Moving pictures that go with the music") { x.sub = Sub.Visuals } }
    item { MenuRow("Headphones", "Even out how your headphones sound") { x.sub = Sub.Phones } }
    item { MenuRow("Sound", "Room for boosts, sliders, curve detail, auto save") { x.sub = Sub.Sound } }
    item { MenuRow("Presets by themselves", "Which preset loads with which output") { x.sub = Sub.Auto } }
    item { MenuRow("Headphones and buttons", "Play when connected, pause at zero volume") { x.sub = Sub.Buttons } }
    item { MenuRow("Look", "Daily quote, screen, how values are written") { x.sub = Sub.Look } }
    item { MenuRow("Save a backup", "Every setting and preset in one file") { x.host.writeFile("HEM EQ backup.json", Store.text().toByteArray()) } }
    item { MenuRow("Bring a backup back", "Replaces the settings and presets you have now") { x.host.readFile { _, b ->
        x.menu("Replace everything?", "Your settings and presets now are swapped for the ones in the file", Choice("Keep mine") { }, Choice("Replace", alarm = true) { x.host.say(if (Store.restore(String(b))) "Your backup is back." else "That is not a backup from this app.") }) } } }
    item { MenuRow("Close HEM EQ", "Stops the equalizer and closes the app all the way") { x.quit() } }
    item { MenuRow("Help", "When nothing changes, or it sounds wrong") { x.sub = Sub.Help } }
    item { MenuRow("About", "Version and licenses") { x.sub = Sub.About } }
}

@Composable
private fun SubPage(at: Sub, x: Screens, phones: Int) {
    var find by remember(at) { mutableStateOf(TextFieldValue("")) }
    Page(at.title, { x.sub = at.up }, x.tab, x, { if (at == Sub.Phones && phones > 0) Field(find, { find = it }, "Maker and model of your headphones") }) {
    val s = Store.saved
    val n = Store.now
    fun set(f: (Saved) -> Saved) = Store.change(f)
    val list = Modifier.weight(1f).fillMaxWidth()
    when (at) {
        Sub.FindApps -> {
            val all by produceState<List<Pair<String, String>>?>(null) {
                value = withContext(Dispatchers.IO) {
                    val pm = x.host.packageManager
                    pm.queryIntentActivities(Intent(Intent.ACTION_MAIN).addCategory(Intent.CATEGORY_LAUNCHER), 0).map { it.activityInfo.packageName }.distinct().filter { it != x.host.packageName }
                        .map { it to EqService.label(x.host, it) }.sortedBy { it.second.lowercase() }
                }
            }
            LazyColumn(list) { items(all ?: emptyList(), { it.first }) { (id, name) ->
                val on = s.apps[id]?.on == true
                MenuRow(name, "", { Toggle(on, name, { x.app(id, it) }) }) { x.app(id, !on) }
            } }
        }
        Sub.Setup -> LazyColumn(list) {
            if (n.permission) item { Words("The permission is given. You can pick apps on the Apps page.") }
            else {
                val installed = Helper.installed(x.host)
                item { Words("Your phone keeps apps from seeing what other apps play. To work on some apps only, this app needs one extra permission. You give it once. It stays until you remove the app.") }
                item { Words("A free app called Shizuku can hand it over, with no computer.") }
                item { Head("1. Get Shizuku") }
                item { Words(if (installed) "It is on your phone." else "It is free, from its own maker.") }
                if (!installed) item { Push("Open its download page", { x.host.open("https://shizuku.rikka.app/download/") }, Modifier.padding(horizontal = 20.dp).fillMaxWidth()) }
                item { Head("2. Start it") }
                item { Words("Open Shizuku and follow its steps for wireless debugging until it says it is running.") }
                if (installed) item { Push("Open Shizuku", { x.host.packageManager.getLaunchIntentForPackage(Helper.APP)?.let(x.host::startActivity) }, Modifier.padding(horizontal = 20.dp).fillMaxWidth()) }
                item { Head("3. Give the permission") }
                item { Push("Give it now", { if (!Helper.running()) x.host.helperSays = "Shizuku is not running yet. Do steps 1 and 2 first." else x.host.helper.ask() }, Modifier.padding(horizontal = 20.dp, vertical = 6.dp).fillMaxWidth(), Look.Filled) }
                item { Words("A phone restart may be needed once afterwards.") }
            }
            if (x.host.helperSays.isNotEmpty()) item { Words(x.host.helperSays) }
        }
        Sub.Phones -> {
            val q = find.text.trim()
            val found by produceState(emptyList<Phone>(), q) { value = if (q.length < 2) emptyList() else withContext(Dispatchers.Default) { Native.phones(q, false) } }
            LazyColumn(list) {
                when {
                    phones == 0 -> item { Words("This build came without the headphone list.") }
                    q.length < 2 -> item { Words("Type the maker and model of your headphones. The correction evens out their sound. It becomes one of your own presets, so you can change it.") }
                    found.isEmpty() -> item { Words("Nothing in the list has that name.") }
                }
                items(found) { p -> MenuRow(p.name, "Measured by ${p.by}${if (p.rig.isEmpty()) "" else ", ${p.rig}"}") {
                    x.menu(p.name, "", Choice("Use free bands", "Closest to the measurement") { x.usePhone(p, false) }, Choice("Use 10 sliders", "Easier to change by hand") { x.usePhone(p, true) })
                } }
            }
        }
        Sub.Sound -> LazyColumn(list) {
            item { Head("Loudness") }
            item { Choose(x, "Room for boosts", "Presets turn the music down so their boosts do not distort. The less room, the louder it stays. The limiter catches most of what is left.", s.drop, listOf(Triple(0, "Full", "Cleanest"), Triple(1, "Half", "In between"), Triple(2, "None", "Loudest"))) { v -> set { it.copy(drop = v) } } }
            item { Flip("Use the volume's spare room", "When the volume is not at full there is free room already, so the music is turned down less.", s.spare) { v -> set { it.copy(spare = v) } } }
            item { Flip("Also on Bluetooth", "Only if Media volume sync is off for your headphones. With it on, the phone always sends full level and there is no spare room.", s.spareBluetooth) { v -> set { it.copy(spareBluetooth = v) } } }
            item { Flip("Hold overlapping bands", "Boosts that sit on top of each other never push louder than the highest one", s.sound.trim) { v -> set { it.copy(sound = it.sound.copy(trim = v)) } } }
            item { Head("Curve") }
            item { MenuRow("Number of sliders", "5 to 32, or your own spread", { Txt("${s.sound.sliders.size}", body(14, LocalSkin.current.warm, FontWeight.SemiBold)) }) { x.sliderMenu() } }
            val ways = listOf(Triple(false, "Smooth", "The curve follows the strongest one"), Triple(true, "Add up", "Each one adds to its neighbors"))
            item { Choose(x, "When sliders overlap", "", s.sound.slidersAdd, ways) { v -> set { it.copy(sound = it.sound.copy(slidersAdd = v)) } } }
            item { Choose(x, "When free bands overlap", "Headphone corrections need Add up", s.sound.bandsAdd, ways) { v -> set { it.copy(sound = it.sound.copy(bandsAdd = v)) } } }
            item { Choose(x, "Curve detail", "", s.detail, Detail.entries.map { Triple(it, it.title, it.detail) }) { v -> set { it.copy(detail = v) } } }
            item { Head("Presets") }
            item { Flip("Save changes by itself", "Changes go straight into the preset, if it is one of yours", s.autoSave) { v -> set { it.copy(autoSave = v) } } }
            item { Flip("Offer headphone corrections", "Asks once when new headphones connect", s.suggest) { v -> set { it.copy(suggest = v, asked = if (v) emptySet() else it.asked) } } }
        }
        Sub.Auto -> LazyColumn(list) {
            item { Words("Pick a preset for a kind of output. It loads by itself when the sound goes there.") }
            items(listOf(Kind.Speaker, Kind.Bluetooth, Kind.Wired, Kind.Usb)) { k ->
                MenuRow(k.title.replaceFirstChar { it.uppercase() }, s.forKind[k] ?: "Nothing. The sound stays as it is.") {
                    x.menu(k.title.replaceFirstChar { it.uppercase() }, "", Choice("Nothing", on = k !in s.forKind) { set { it.copy(forKind = it.forKind - k) } }, *Store.presets().map { p -> Choice(p.name, on = p.name == s.forKind[k]) { set { it.copy(forKind = it.forKind + (k to p.name)) } } }.toTypedArray())
                }
            }
            if (s.forDevice.isNotEmpty()) {
                item { Head("Your devices") }
                items(s.forDevice.toList()) { (d, p) -> MenuRow(d.substringAfter(' '), p) { x.menu(d.substringAfter(' '), p, Choice("Stop loading it", alarm = true) { set { it.copy(forDevice = it.forDevice - d) } }) } }
            }
            item { Words("To tie a preset to one device, open that preset's menu while the device is connected.") }
        }
        Sub.Look -> LazyColumn(list) {
            item { Flip("Daily quote", "One line a day. It changes at midnight.", s.quote) { v -> set { it.copy(quote = v) } } }
            val kinds = listOf(Triple(Shown.Db, "dB", ""), Triple(Shown.Percent, "%", ""), Triple(Shown.Hidden, "Hidden", ""))
            item { Choose(x, "Slider values", "", s.eqShown, kinds) { v -> set { it.copy(eqShown = v) } } }
            item { Choose(x, "Bass and treble values", "", s.toneShown, kinds) { v -> set { it.copy(toneShown = v) } } }
            item { Flip("Draw what is playing", "Bars behind the curve show which pitches are playing, not how loud it is. Android calls this permission \"microphone\". Nothing is recorded.", x.host.bars.allowed) { v -> if (v) x.host.askToDraw() else x.host.say("Turn it off in the phone's settings, under this app's permissions.") } }
            item { Flip("Keep the screen on", "While this app is open", s.awake) { v -> set { it.copy(awake = v) } } }
            item { Flip("Hide the phone's top bar", "Swipe down to see it", s.hideBar) { v -> set { it.copy(hideBar = v) } } }
            item { Choose(x, "Screen direction", "", s.turn, listOf(Triple(Turn.Follow, "Follow the phone", ""), Triple(Turn.Upright, "Upright", ""), Triple(Turn.Sideways, "Sideways", ""))) { v -> set { it.copy(turn = v) } } }
        }
        Sub.Buttons -> LazyColumn(list) {
            item { Flip("Play when a cable goes in", "Wired or USB headphones. The app that played last goes on.", s.resumeWired) { v -> set { it.copy(resumeWired = v) } } }
            item { Flip("Play when Bluetooth connects", "The app that played last goes on", s.resumeBluetooth) { v -> set { it.copy(resumeBluetooth = v) } } }
            item { Flip("Pause at zero volume", "And go on when you turn it up again", s.pauseAtZero) { v -> set { it.copy(pauseAtZero = v) } } }
            item { Flip("Start with the phone", "The equalizer is on after a restart, without opening the app", s.boot) { v -> set { it.copy(boot = v) } } }
        }
        Sub.Visuals -> LazyColumn(list) {
            val stage = x.stage()
            item { GrooveSlide(s.visualsGroove, x::groove, LocalSkin.current.text, tall = true) }
            item { ShineSlide(s.visualsShine, x::shine, LocalSkin.current.text, tall = true) }
            item { Flip("Play only my likes", if (com.hybridelitemafia.unleashed.equalizer.Visuals.known(x.host, s.liked) == 0) "You have no likes yet, so everything plays" else "Off: everything you did not kick out", s.visualsOnlyLiked) { v -> set { it.copy(visualsOnlyLiked = v) } } }
            item { Choose(x, "Open them", "", s.visualsFull, listOf(Triple(false, "In the window", "Where the curve is"), Triple(true, "Full screen", "The whole phone"))) { v -> set { it.copy(visualsFull = v) } } }
            item { Choose(x, "A new one every", "", s.visualsSeconds, listOf(5, 10, 20, 30).map { Triple(it, "$it seconds", "") } + Triple(0, "Stay on this one", "Until you press Next")) { v -> set { it.copy(visualsSeconds = v) } } }
            item { Flip("Keep the screen on", "While the visuals show", s.visualsAwake) { v -> set { it.copy(visualsAwake = v) } } }
            item { MenuRow("My likes", "${com.hybridelitemafia.unleashed.equalizer.Visuals.known(x.host, s.liked)}") { x.sub = Sub.Likes } }
            item { MenuRow("Kicked out", "${com.hybridelitemafia.unleashed.equalizer.Visuals.known(x.host, s.kicked)}") { x.sub = Sub.Kicked } }
            item { MenuRow("All the looks", "Start any of the ${com.hybridelitemafia.unleashed.equalizer.Visuals.looks(x.host).size}") { x.sub = Sub.Wall } }
            item { MenuRow("My picture", if (x.host.hasPhoto) "Used in Photo Star, Photo Storm and Photo Tunnel. Tap to change it." else "Pick a photo for Photo Star, Photo Storm and Photo Tunnel. The first two only play when there is one.") {
                if (x.host.hasPhoto) x.menu("My picture", "", Choice("Pick another") { x.host.pickPhoto() }, Choice("Take it out", alarm = true) { x.host.dropPhoto() }) else x.host.pickPhoto() } }
            if (!x.host.bars.allowed) item { MenuRow("Let them hear the music", "They run now, but not with the music") { x.letHear() } }
            if (stage.left.isNotEmpty()) item { MenuRow("Left out on this phone: ${stage.left.keys.joinToString()}", stage.left.values.distinct().joinToString(". ") + ". Tap to try again.") { stage.tryAgain() } }
        }
        Sub.Likes -> Voted(list, s.liked, "None yet. Press the thumb up under a visual you like.") { v -> x.menu(v.name, "", Choice("Play it") { x.play(v) }, Choice("Take the like back") { set { it.copy(liked = it.liked - v.id) } }) }
        Sub.Kicked -> Voted(list, s.kicked, "None. The thumb down under a visual kicks it out, and it lands here.", { Push("Bring them all back", { set { it.copy(kicked = emptySet()) } }, Modifier.padding(horizontal = 20.dp, vertical = 8.dp).fillMaxWidth(), Look.Filled) }) { v ->
            x.menu(v.name, "", Choice("Bring it back") { set { it.copy(kicked = it.kicked - v.id) } }) }
        Sub.Wall -> Wall(list) { l -> x.play(com.hybridelitemafia.unleashed.equalizer.Visuals.versions(x.host).filter { it.look === l }.let { all -> all.firstOrNull { it.id !in s.kicked } ?: all.first() }) }
        Sub.Help -> LazyColumn(list) {
            item { Head("Nothing changes") }
            item { Words("Turn off any other equalizer app, and sound effects in the phone's own settings. Only one can hold the sound. Then close the music app all the way and open it again.") }
            item { Words("Some phones do not allow an equalizer on everything. Then turn off \"Everything\" on the Apps page and pick your apps.") }
            item { Head("An app is not in the list") }
            item { Words("Many music apps announce themselves when they start. Others do not, and need the one-time permission on the Apps page.") }
            item { Head("Everything got quieter") }
            item { Words("Go to Menu, Too quiet? It says what turns the music down, and one tap turns that off.") }
            item { Head("It crackles, or voices and picture do not match") }
            item { Words("Go to Menu, Sound, Curve detail and pick Quick. If it still sounds broken, pick Simple.") }
            item { Head("It stops after a while") }
            item { Words("The phone may be closing it to save battery. Let this app run without limits.") }
            item { Push("Open battery settings", { x.host.startActivity(Intent(android.provider.Settings.ACTION_APPLICATION_DETAILS_SETTINGS, android.net.Uri.fromParts("package", x.host.packageName, null))) }, Modifier.padding(horizontal = 20.dp, vertical = 8.dp).fillMaxWidth()) }
        }
        Sub.About -> LazyColumn(list) {
            item { Words("HEM Unleashed EQ ${x.host.packageManager.getPackageInfo(x.host.packageName, 0).versionName}") }
            item { Words("Copyright 2026 Hybrid Elite Mafia. Free software under the GNU General Public License, version 3 or later. The artwork is all rights reserved.") }
            item { MenuRow("Source code", "github.com/The-Hybrid-Elite-Mafia/hem-unleashed") { x.host.open("https://github.com/The-Hybrid-Elite-Mafia/hem-unleashed") } }
            item { Words("Made with these, thank you:") }
            for (f in x.host.assets.list("licenses").orEmpty()) item { MenuRow(f.substringBeforeLast('.').replace('-', ' '), "License") { val t = x.host.assets.open("licenses/$f").use { String(it.readBytes()) }; x.over = Over.Facts(f.substringBeforeLast('.')) { t.split("\n\n").map { "" to it } } } }
        }
    }
}
}
