// HEM Unleashed. Copyright (C) 2026 Hybrid Elite Mafia. GPL-3.0-or-later.
package com.hybridelitemafia.unleashed.equalizer

import android.annotation.SuppressLint
import android.content.Context
import android.os.Handler
import android.os.Looper
import android.util.AtomicFile
import androidx.compose.runtime.*
import org.json.JSONArray
import org.json.JSONObject
import java.io.File
import kotlin.math.pow

/** What the owner chose for one app. */
@Immutable
data class AppChoice(val name: String, val on: Boolean = true, val preset: String = "", val seen: Long = 0)

enum class Kind(val title: String) { Wired("wired headphones"), Speaker("the phone's speaker"), Bluetooth("Bluetooth"), Usb("USB"), Cast("casting"), Other("other outputs") }
enum class Shown { Hidden, Db, Percent }
enum class Turn { Follow, Upright, Sideways }

/** Everything that is remembered. */
@Immutable
data class Saved(
    val on: Boolean = true,
    val sound: Sound = Sound(), val preset: String = "Flat", val changed: Boolean = false,
    val limiter: Boolean = true, val balance: Double = 0.0, val squeeze: Squeeze = Squeeze(), val locked: Set<Int> = emptySet(),
    /** One curve on everything the phone plays, or only on the picked apps. */
    val everything: Boolean = true, val apps: Map<String, AppChoice> = emptyMap(),
    val presets: List<Preset> = emptyList(),
    /** Preset names that load by themselves, by output kind and by device. */
    val forKind: Map<Kind, String> = emptyMap(), val forDevice: Map<String, String> = emptyMap(),
    /** 0 all, 1 half, 2 none of the drop a preset asks for. */
    val drop: Int = 2, val spare: Boolean = true, val spareBluetooth: Boolean = false,
    val detail: Detail = Detail.Normal,
    val autoSave: Boolean = false, val suggest: Boolean = true, val asked: Set<String> = emptySet(),
    val eqShown: Shown = Shown.Db, val toneShown: Shown = Shown.Db,
    val quote: Boolean = true, val awake: Boolean = false, val hideBar: Boolean = false, val turn: Turn = Turn.Follow,
    val resumeWired: Boolean = false, val resumeBluetooth: Boolean = false, val pauseAtZero: Boolean = false, val boot: Boolean = true,
    /** Visuals: liked and kicked out by Item::id(). The owner's own truck starts out liked. */
    val liked: Set<String> = setOf(Version.OWN), val kicked: Set<String> = emptySet(), val visualsOnlyLiked: Boolean = false,
    /** Seconds until the next one. 0: stay on this one. */
    val visualsSeconds: Int = 10, val visualsFull: Boolean = false, val visualsAwake: Boolean = true, val visualsAsked: Boolean = false,
    /** How much the music pulses, swirls and spins the picture, in percent. */
    val visualsGroove: Int = 100,
    /** How much of the 3D shine, in percent. */
    val visualsShine: Int = 100,
)

/** What is true right now. Never saved, never guessed. */
@Immutable
data class Now(
    val running: Boolean = false, val playing: Boolean = false,
    /** Apps the curve sits on right now that are playing. Empty when it is on everything. */
    val apps: List<String> = emptyList(), val attached: Boolean = false, val taken: Boolean = false, val points: Int = 0, val sessions: Int = 0,
    val problem: String = "", val kind: Kind = Kind.Other, val device: String = "", val rate: Int = 0,
    val volume: Int = 0, val volumeMost: Int = 15, val spareDb: Double = 0.0, val permission: Boolean = false,
)

/** The one place that holds the settings. Main thread only; [listeners] hear every change. */
@SuppressLint("StaticFieldLeak")  // only ever the application context
object Store {
    var saved by mutableStateOf(Saved()); private set
    var now by mutableStateOf(Now()); private set
    private lateinit var file: AtomicFile
    lateinit var app: Context; private set
    private val main = Handler(Looper.getMainLooper())
    val listeners = mutableListOf<() -> Unit>()
    private val write = Runnable { flush() }
    private val listed by derivedStateOf { saved.presets + Native.builtIns.filter { b -> saved.presets.none { it.name == b.name } } }

    fun start(c: Context) {
        if (::app.isInitialized) return
        app = c.applicationContext
        file = AtomicFile(File(app.filesDir, "settings.json"))
        try { saved = read(JSONObject(String(file.readFully()))) } catch (_: java.io.IOException) { } catch (_: org.json.JSONException) { }
    }

    fun change(f: (Saved) -> Saved) {
        val new = f(saved)
        if (new == saved) return
        saved = new
        main.removeCallbacks(write)
        main.postDelayed(write, 400)
        listeners.toList().forEach { it() }
    }
    fun live(f: (Now) -> Now) { val n = f(now); if (n != now) now = n }
    fun flush() {
        main.removeCallbacks(write)
        val out = try { file.startWrite() } catch (_: java.io.IOException) { return }
        try { out.write(text().toByteArray()); file.finishWrite(out) } catch (_: java.io.IOException) { file.failWrite(out) }
    }

    // ---- presets
    fun presets() = listed
    fun find(name: String) = listed.firstOrNull { it.name == name }

    /** A knob or slider moved. */
    fun sound(s: Sound) = change { x ->
        val own = x.autoSave && x.presets.any { it.name == x.preset }
        x.copy(sound = s, changed = !own, presets = if (own) x.presets.map { if (it.name == x.preset) it.copy(sound = s) else it } else x.presets)
    }
    /** Loads one. How bands overlap is a setting, not part of a preset. */
    fun load(name: String) = find(name)?.let { p -> change { it.copy(sound = with(p.sound, it.sound), preset = p.name, changed = false, locked = emptySet()) } }
    private fun with(new: Sound, old: Sound) = new.copy(trim = old.trim, slidersAdd = old.slidersAdd, bandsAdd = old.bandsAdd,
        sliders = if (new.parametric) old.sliders else new.sliders, bands = if (new.parametric) new.bands else old.bands)

    fun save(name: String) = change { x -> x.copy(presets = x.presets.filter { it.name != name } + Preset(name, x.sound, true), preset = name, changed = false) }
    /** Adds presets from a file, never writing over one that sounds different. Gives back their names. */
    fun add(new: List<Preset>): List<String> {
        val names = mutableListOf<String>()
        change { x ->
            var all = x.presets
            for (p in new) {
                val base = p.name.trim().ifEmpty { "Preset" }.take(80)
                val name = generateSequence(1) { it + 1 }.map { if (it == 1) base else "$base $it" }
                    .first { n -> all.none { it.name == n && it.sound != p.sound } && Native.builtIns.none { it.name == n } }
                if (all.none { it.name == name }) all = all + Preset(name, p.sound, true)
                names += name
            }
            x.copy(presets = all)
        }
        return names
    }
    fun rename(from: String, to: String) = change { x ->
        fun n(s: String) = if (s == from) to else s
        x.copy(presets = x.presets.filter { it.name != to || from == to }.map { it.copy(name = n(it.name)) }, preset = n(x.preset), forKind = x.forKind.mapValues { n(it.value) },
            forDevice = x.forDevice.mapValues { n(it.value) }, apps = x.apps.mapValues { (_, a) -> a.copy(preset = n(a.preset)) })
    }
    fun remove(name: String) = change { x ->
        x.copy(presets = x.presets.filter { it.name != name }, changed = x.changed || x.preset == name, forKind = x.forKind.filterValues { it != name },
            forDevice = x.forDevice.filterValues { it != name }, apps = x.apps.mapValues { (_, a) -> if (a.preset == name) a.copy(preset = "") else a })
    }
    fun usedWith(name: String) = saved.forKind.filterValues { it == name }.keys.map { it.title } + saved.forDevice.filterValues { it == name }.keys.map { it.substringAfter(' ') } +
        saved.apps.values.filter { it.preset == name }.map { it.name }

    /** Takes away everything that turns the music down. The curve stays. */
    fun louder() = change { it.copy(drop = 2, limiter = true, squeeze = it.squeeze.copy(on = false)) }
    /** Back to a flat, untouched sound. Presets, apps and the other settings stay. */
    fun reset() = change { it.copy(sound = with(Sound(parametric = it.sound.parametric, sliders = it.sound.sliders.map { s -> s.first to 0.0 }), it.sound).copy(bands = emptyList()),
        preset = "", changed = false, locked = emptySet(), limiter = true, balance = 0.0, squeeze = Squeeze()) }

    // ---- saving
    fun text(): String = write(saved).toString(1)
    /** A backup file. False if it is not one of ours. */
    fun restore(t: String): Boolean {
        val new = try { JSONObject(t).takeIf { it.optString("what") == WHAT }?.let(::read) } catch (_: org.json.JSONException) { null } ?: return false
        val o = saved
        // A backup from before there were visuals says nothing about them.
        change { if (JSONObject(t).has("visuals")) new else new.copy(liked = o.liked, kicked = o.kicked, visualsOnlyLiked = o.visualsOnlyLiked, visualsSeconds = o.visualsSeconds, visualsFull = o.visualsFull, visualsAwake = o.visualsAwake, visualsAsked = o.visualsAsked, visualsGroove = o.visualsGroove, visualsShine = o.visualsShine) }
        return true
    }

    private const val WHAT = "HEM Unleashed EQ settings"
    private fun write(x: Saved) = JSONObject().apply {
        put("what", WHAT); put("version", 2)
        put("on", x.on); put("sound", numbers(x.sound)); put("preset", x.preset); put("changed", x.changed)
        put("limiter", x.limiter); put("balance", x.balance); put("locked", JSONArray(x.locked.toList()))
        val c = x.squeeze
        put("compressor", JSONArray(listOf(if (c.on) 1.0 else 0.0, c.threshold, c.ratio, c.gain, c.attack, c.release, c.hz, c.knee, c.gate, c.expand)))
        put("everything", x.everything)
        put("apps", JSONObject().also { o -> x.apps.forEach { (k, a) -> o.put(k, JSONObject().put("name", a.name).put("on", a.on).put("preset", a.preset).put("seen", a.seen)) } })
        put("presets", JSONArray().also { a -> x.presets.forEach { a.put(JSONObject().put("name", it.name).put("sound", numbers(it.sound))) } })
        put("forKind", JSONObject().also { o -> x.forKind.forEach { (k, v) -> o.put(k.name, v) } })
        put("forDevice", JSONObject().also { o -> x.forDevice.forEach { (k, v) -> o.put(k, v) } })
        put("drop", x.drop); put("spare", x.spare); put("spareBluetooth", x.spareBluetooth); put("detail", x.detail.name)
        put("autoSave", x.autoSave); put("suggest", x.suggest); put("asked", JSONArray(x.asked.toList())); put("eqShown", x.eqShown.name); put("toneShown", x.toneShown.name)
        put("quote", x.quote); put("awake", x.awake); put("hideBar", x.hideBar); put("turn", x.turn.name)
        put("resumeWired", x.resumeWired); put("resumeBluetooth", x.resumeBluetooth); put("pauseAtZero", x.pauseAtZero); put("boot", x.boot)
        put("visuals", JSONObject().put("liked", JSONArray(x.liked.toList())).put("out", JSONArray(x.kicked.toList())).put("onlyLiked", x.visualsOnlyLiked).put("seconds", x.visualsSeconds).put("full", x.visualsFull).put("awake", x.visualsAwake).put("asked", x.visualsAsked).put("groove", x.visualsGroove).put("shine", x.visualsShine))
    }
    private fun numbers(s: Sound) = JSONArray(s.pack().toList())
    /** Through the engine's own checks, so a damaged file can never load a wild value. */
    private fun sound(a: JSONArray?): Sound? = a?.let { j ->
        try { Sound.unpack(Native.clean(DoubleArray(j.length()) { j.getDouble(it) })) } catch (_: RuntimeException) { null }
    }
    private fun JSONObject.map() = keys().asSequence().toList()
    private inline fun <reified T : Enum<T>> pick(s: String, or: T) = enumValues<T>().firstOrNull { it.name == s } ?: or
    private fun read(o: JSONObject): Saved {
        val d = Saved()
        val c = o.optJSONArray("compressor")
        val v = o.optJSONObject("visuals")
        fun ids(k: String, or: Set<String>) = v?.optJSONArray(k)?.let { a -> List(a.length()) { a.optString(it) }.toSet() } ?: or
        fun k(i: Int, or: Double, low: Double, high: Double) = (c?.optDouble(i, or) ?: or).let { if (it.isNaN()) or else it.coerceIn(low, high) }
        return Saved(
            on = o.optBoolean("on", d.on), sound = sound(o.optJSONArray("sound")) ?: d.sound, preset = o.optString("preset", d.preset), changed = o.optBoolean("changed"),
            limiter = o.optBoolean("limiter", true), balance = o.optDouble("balance", 0.0).let { if (it.isNaN()) 0.0 else it.coerceIn(-1.0, 1.0) },
            locked = o.optJSONArray("locked")?.let { a -> List(a.length()) { a.optInt(it) }.toSet() } ?: emptySet(),
            squeeze = Squeeze(k(0, 0.0, 0.0, 1.0) != 0.0, k(1, -24.0, -80.0, 0.0), k(2, 4.0, 1.0, 50.0), k(3, 0.0, 0.0, 40.0), k(4, 2.5, 1.0, 500.0), k(5, 60.0, 1.0, 2000.0),
                k(6, 20000.0, 40.0, 20000.0), k(7, 6.0, 0.0, 24.0), k(8, -90.0, -90.0, 0.0), k(9, 1.0, 1.0, 50.0)),
            everything = o.optBoolean("everything", true),
            apps = o.optJSONObject("apps")?.let { a -> a.map().mapNotNull { n -> a.optJSONObject(n)?.let { n to AppChoice(it.optString("name", n), it.optBoolean("on", true), it.optString("preset"), it.optLong("seen")) } }.toMap() } ?: emptyMap(),
            presets = o.optJSONArray("presets")?.let { a -> List(a.length()) { a.optJSONObject(it) }.mapNotNull { p -> sound(p?.optJSONArray("sound"))?.let { Preset(p!!.optString("name", "Preset"), it, true) } }.distinctBy { it.name } } ?: emptyList(),
            forKind = o.optJSONObject("forKind")?.let { a -> a.map().mapNotNull { n -> Kind.entries.firstOrNull { it.name == n }?.let { it to a.optString(n) } }.toMap() } ?: emptyMap(),
            forDevice = o.optJSONObject("forDevice")?.let { a -> a.map().associateWith { a.optString(it) } } ?: emptyMap(),
            drop = if (o.optInt("version", 1) < 2) d.drop else o.optInt("drop", d.drop).coerceIn(0, 2) /* until version 2 it started out turning the music down */, spare = o.optBoolean("spare", d.spare), spareBluetooth = o.optBoolean("spareBluetooth"), detail = pick(o.optString("detail"), d.detail),
            autoSave = o.optBoolean("autoSave"), suggest = o.optBoolean("suggest", true), asked = o.optJSONArray("asked")?.let { a -> List(a.length()) { a.optString(it) }.toSet() } ?: emptySet(),
            eqShown = pick(o.optString("eqShown"), d.eqShown), toneShown = pick(o.optString("toneShown"), d.toneShown),
            quote = o.optBoolean("quote", true), awake = o.optBoolean("awake"), hideBar = o.optBoolean("hideBar"), turn = pick(o.optString("turn"), d.turn),
            resumeWired = o.optBoolean("resumeWired"), resumeBluetooth = o.optBoolean("resumeBluetooth"), pauseAtZero = o.optBoolean("pauseAtZero"), boot = o.optBoolean("boot", true),
            liked = ids("liked", d.liked), kicked = ids("out", d.kicked), visualsOnlyLiked = v?.optBoolean("onlyLiked") ?: false,
            visualsSeconds = (v?.optInt("seconds", 10) ?: 10).let { if (it in listOf(0, 5, 10, 20, 30)) it else 10 },
            visualsFull = v?.optBoolean("full") ?: false, visualsAwake = v?.optBoolean("awake", true) ?: true, visualsAsked = v?.optBoolean("asked") ?: false,
            visualsGroove = (v?.optInt("groove", 100) ?: 100).coerceIn(0, 200), visualsShine = (v?.optInt("shine", 100) ?: 100).coerceIn(0, 100),
        )
    }
}

/** The sound for one app, or for everything when it is null. */
fun Saved.shape(app: AppChoice?, spareDb: Double): Shape {
    val own = app?.preset?.takeIf { it.isNotEmpty() }?.let { Store.find(it)?.sound }?.copy(trim = sound.trim, slidersAdd = sound.slidersAdd, bandsAdd = sound.bandsAdd)
    return Shape(own ?: sound, squeeze, limiter, balance, Room(1 - drop / 2.0, spareDb))
}
fun evenSpread(count: Int, first: Double, last: Double) = DoubleArray(count) { first * (last / first).pow(it / (count - 1.0)) }
