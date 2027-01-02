// HEM Unleashed. Copyright (C) 2026 Hybrid Elite Mafia. GPL-3.0-or-later.
package com.hybridelitemafia.unleashed.player

import android.graphics.Bitmap
import android.content.pm.ActivityInfo
import android.view.WindowManager
import androidx.activity.SystemBarStyle
import androidx.activity.compose.BackHandler
import androidx.activity.enableEdgeToEdge
import androidx.compose.foundation.*
import androidx.compose.foundation.layout.*
import androidx.compose.foundation.lazy.*
import androidx.compose.runtime.*
import androidx.compose.ui.*
import androidx.compose.ui.graphics.*
import androidx.compose.ui.platform.LocalDensity
import androidx.compose.ui.draw.alpha
import androidx.compose.ui.semantics.*
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.text.input.TextFieldValue
import androidx.compose.ui.unit.*
import androidx.lifecycle.Lifecycle
import androidx.lifecycle.compose.LocalLifecycleOwner
import androidx.lifecycle.repeatOnLifecycle
import com.hybridelitemafia.unleashed.player.ui.*
import kotlinx.coroutines.delay
import kotlinx.coroutines.launch
import java.text.DateFormat
import java.util.Date

sealed class Place {
    object Player : Place()
    object Eq : Place()
    object Search : Place()
    object Menu : Place()
    object Folders : Place()
    object Lyrics : Place()
    object Phones : Place()
    object Lists : Place()
    object Backup : Place()
    object Find : Place()
    object Keys : Place()
    object Wall : Place()
    object LeftOut : Place()
    data class Voted(val liked: Boolean) : Place()
    data class Check(val song: Song) : Place()
    data class Tags(val songs: List<Song>) : Place()
    data class Settings(val page: String) : Place()
    /** A list of songs, or a list of groups when `key` is null for a kind that has groups. */
    data class Library(val kind: Kind, val key: String? = null, val title: String = "", val search: String = "") : Place()
}

/** Every list, in the order of the buttons. The first eight are shown until the listener chooses. */
val AllLists = listOf(Kind.AllSongs, Kind.Album, Kind.Artist, Kind.Folder, Kind.Playlist, Kind.Queue, Kind.Genre, Kind.Streams,
    Kind.FolderTree, Kind.AlbumArtist, Kind.Composer, Kind.Year, Kind.RecentlyAdded, Kind.RecentlyPlayed, Kind.MostPlayed, Kind.TopRated, Kind.LowRated, Kind.Long, Kind.Bookmarks)
private fun chip(k: Kind) = when (k) { Kind.AllSongs -> "All Songs"; Kind.AlbumArtist -> "Album art."; Kind.RecentlyAdded -> "New"; Kind.RecentlyPlayed -> "Recent"; Kind.MostPlayed -> "Most"; Kind.TopRated -> "Top"; Kind.LowRated -> "Low"; Kind.Long -> "Long"; Kind.FolderTree -> "Tree"; else -> k.title }
private const val QUEUE = 1L

/** Song rows, read from the library a hundred at a time as they scroll into view. */
class Rows(val ids: LongArray) {
    private val pages = mutableStateMapOf<Int, List<Song>>()
    private val asked = HashSet<Int>()
    fun song(i: Int): Song? {
        val p = i / 100
        val got = pages[p]
        if (got == null && asked.add(p)) Core.go { pages[p] = Core.io { Core.songs(ids.slice(p * 100 until minOf(ids.size, p * 100 + 100))) } }
        return got?.getOrNull(i % 100)
    }
}

class Screens(val host: MainActivity) {
    val trail = mutableStateListOf<Place>(Place.Player)
    var over by mutableStateOf<Over?>(null)
    var picking by mutableStateOf(false)
    var begun = false
    var picked by mutableStateOf(emptySet<Int>())
    /** How each kind of list is shown. Remembered. */
    private val kept = mutableStateMapOf<String, String>()
    fun keptText(name: String) = kept[name] ?: Core.get(name)
    fun keep(name: String, v: String) { kept[name] = v; Core.set(name, v) }
    private fun order(name: String): Pair<Int, Boolean> = keptText(name).split(' ').let { (it[0].toIntOrNull() ?: 0) to (it.getOrNull(1) == "1") }
    fun sort(k: Kind) = order("sort.${k.name}").let { (Sort.entries.getOrNull(it.first) ?: Sort.Natural) to it.second }
    fun sort(k: Kind, s: Sort, down: Boolean) = keep("sort.${k.name}", "${s.ordinal} ${if (down) 1 else 0}")
    fun groupSort(k: Kind) = order("groups.${k.name}").let { (GroupSort.entries.getOrNull(it.first) ?: GroupSort.Title) to it.second }
    fun groupSort(k: Kind, s: GroupSort, down: Boolean) = keep("groups.${k.name}", "${s.ordinal} ${if (down) 1 else 0}")
    fun covers(k: Kind) = keptText("covers.${k.name}") == "1"
    fun covers(k: Kind, on: Boolean) = keep("covers.${k.name}", if (on) "1" else "0")
    val chips: List<Kind> get() = keptText("lists.shown").split(',').mapNotNull { n -> AllLists.firstOrNull { it.name == n } }.ifEmpty { AllLists.take(8) }
    fun chips(v: List<Kind>) = keep("lists.shown", AllLists.filter { it in v }.joinToString(",") { it.name })
    val keys: List<String> get() = keptText("player.keys").split(',').filter { it in PlayerKeys }.ifEmpty { listOf("sleep", "repeat", "shuffle") }
    fun keys(v: List<String>) = keep("player.keys", v.joinToString(","))
    fun newTip(name: String): Boolean { val seen = keptText("tips.seen").split(','); if (name in seen) return false; keep("tips.seen", (seen + name).filter { it.isNotEmpty() }.joinToString(",")); return true }
    fun tipsAgain() { keep("tips.seen", ""); Core.setSetting("look.tips", "1"); Core.message = "Each page explains itself once more" }
    val searched: List<String> get() = keptText("search.last").split('\n').filter { it.isNotEmpty() }
    fun searched(q: String) { if (q.isNotBlank()) keep("search.last", (listOf(q) + searched.filter { !it.equals(q, true) }).take(12).joinToString("\n")) }
    fun forgetSearches() = keep("search.last", "")
    /** The same for settings: remembered once a found setting was changed or its page opened. */
    val looked: List<String> get() = keptText("find.last").split('\n').filter { it.isNotEmpty() }
    fun looked(q: String) { val w = q.trim(); if (w.isNotEmpty()) keep("find.last", (listOf(w) + looked.filter { !it.equals(w, true) }).take(12).joinToString("\n")) }
    fun forgetLooked() = keep("find.last", "")
    /** After a backup came back. */
    fun forgetKept() { kept.clear(); eq.forgetColors(); Visuals.reread() }
    val eq = EqModel(host, { go(Place.Phones) }) { over = it }
    val here get() = trail.last()

    fun go(p: Place) { picking = false; picked = emptySet(); trail.remove(p); trail.add(p) }
    fun back(): Boolean { picking = false; picked = emptySet(); if (trail.size < 2) return false; trail.removeAt(trail.lastIndex); return true }
    fun menu(title: String, detail: String = "", vararg c: Choice?) { over = Over.Menu(title, detail, c.filterNotNull()) }
    fun ask(title: String, start: String = "", number: Boolean = false, ok: String = "Save", done: (String) -> Unit) { over = Over.Ask(title, start, number, ok) { a, _ -> done(a) } }

    fun tab(t: Tab) = go(when (t) { Tab.Library -> trail.lastOrNull { it is Place.Library } ?: Place.Library(chips.first()); Tab.Eq -> Place.Eq; Tab.Search -> Place.Search; Tab.Menu -> Place.Menu })

    fun addTo(ids: List<Long>) = Core.go {
        val lists = Core.io { Core.groups(Kind.Playlist) }
        over = Over.Menu("Add to a playlist", choices = listOf(Choice("New playlist") { newPlaylist(ids) }) + lists.map { g -> Choice(g.title, Core.songs(g.songs)) { Core.change(Do.AddTo, Pack().l(g.key.toLong()).ls(ids), "Added to ${g.title}") } })
    }
    fun newPlaylist(ids: List<Long>) = ask("Name of the playlist") { n -> Core.go {
        val id = Core.io { Native.ask(Do.NewPlaylist, Pack().s(n)).l() }
        if (ids.isNotEmpty()) Core.io { Native.ask(Do.AddTo, Pack().l(id).ls(ids)) }
        Core.changed(); Core.message = "$n is ready"
    } }

    fun songMenu(s: Song, list: ListRef? = null, at: Int = -1) {
        val mine = if (list?.kind == Kind.Playlist) list.key.toLongOrNull() else if (list?.kind == Kind.Queue) QUEUE else null
        val hand = mine != null && list?.sort == Sort.Natural && list.search.isEmpty() && !list.down
        menu(s.title, s.artist,
            Choice("Play next") { Core.enqueue(listOf(s.id), true) },
            Choice("Add to the queue") { Core.enqueue(listOf(s.id), false) },
            Choice("Add to a playlist") { addTo(listOf(s.id)) },
            if (mine != null && hand) Choice("Remove from this list") { Core.change(Do.RemoveItems, Pack().l(mine).list(listOf(at))) } else null,
            if (mine != null && hand && at > 0) Choice("Move up") { Core.change(Do.MoveItems, Pack().l(mine).list(listOf(at)).i(at - 1)) } else null,
            if (mine != null && hand && at > 0) Choice("Move to the top") { Core.change(Do.MoveItems, Pack().l(mine).list(listOf(at)).i(0)) } else null,
            if (mine != null && hand) Choice("Move down") { Core.change(Do.MoveItems, Pack().l(mine).list(listOf(at)).i(at + 2)) } else null,
            Choice(if (s.liked == 1) "Remove the like" else "Like") { Core.like(s.id, if (s.liked == 1) 0 else 1) },
            Choice("Stars", if (s.stars > 0) "${s.stars} of 5" else "None yet") { menu("Stars for ${s.title}", "", *(5 downTo 0).map { n -> Choice(if (n == 0) "None" else "★".repeat(n), on = n == s.stars) { Core.change(Do.Stars, Pack().l(s.id).i(n)) } }.toTypedArray()) },
            if (s.album.isNotEmpty()) Choice("Go to the album", s.album) { find(Kind.Album, s) } else null,
            if (s.artist.isNotEmpty()) Choice("Go to the artist", s.artist) { find(Kind.Artist, s) } else null,
            if (!s.stream) Choice("Go to the folder") { go(Place.Library(Kind.Folder, s.folder, folderName(s.folder))) } else null,
            if (!s.stream) Choice("Lyrics") { if (Core.song?.id == s.id) go(Place.Lyrics) else showLyrics(s) } else null,
            if (!s.stream) Choice("Change the song's details", "Title, artist, cover and more, inside the file") { go(Place.Tags(listOf(s))) } else null,
            if (!s.stream) Choice("Check the sound", "Loudness, dynamics, clipping, and if the file is what it says") { go(Place.Check(s)) } else null,
            Choice("About this file") { about(s) },
            if (!s.stream) Choice("Share") { host.share(listOf(s)) } else null,
            if (!s.stream) Choice("Delete from the phone", alarm = true) { askDelete(listOf(s)) } else null,
            if (s.stream) Choice("Change this station") { station(s) } else null,
            if (s.stream) Choice("Remove this station", alarm = true) { Core.change(Do.Forget, Pack().l(s.id)) } else null)
    }
    fun askDelete(s: List<Song>) = menu("Delete ${if (s.size == 1) s[0].title else Core.songs(s.size)} from the phone?", "The files are gone for good", Choice("Keep") {}, Choice("Delete for good", alarm = true) { host.deleteFiles(s) })
    private fun showLyrics(s: Song) = Core.go { val l = Core.io { Core.lyrics(s.id) }; over = Over.Facts(s.title) { if (l.lines.isEmpty()) listOf("" to "This song has no lyrics with it") else l.lines.map { "" to it.second } } }
    /** The album or artist a song belongs to, by asking the library which group holds it. */
    private fun find(k: Kind, s: Song) = Core.go {
        val want = if (k == Kind.Album) s.album else s.artist
        val g = Core.io { Core.groups(k, want).firstOrNull { g -> s.id in Core.ids(ListRef(k, g.key)) } }
        if (g != null) go(Place.Library(k, g.key, g.title)) else Core.message = "Not in the library any more"
    }
    fun station(s: Song? = null) { over = Over.Ask("Web address", s?.uri ?: "https://", ok = "Save", second = "Name", secondStart = s?.title ?: "") { url, name ->
        if (s == null) Core.change(Do.AddStream, Pack().s(url).s(name), "Added") else Core.change(Do.EditStream, Pack().l(s.id).s(url).s(name), "Saved")
    } }
    fun about(s: Song) { over = Over.Facts(s.title) {
        val day = DateFormat.getDateTimeInstance(DateFormat.MEDIUM, DateFormat.SHORT)
        listOf("Artist" to s.artist, "Album" to s.album, "Album artist" to s.albumArtist, "Composer" to s.composer, "Genre" to s.genre, "Year" to (if (s.year > 0) "${s.year}" else ""),
            "Track" to (if (s.track > 0) "${s.track}" else ""), "Length" to (if (s.lengthMs > 0) clock(s.lengthMs) else ""), "Kind" to s.type,
            "Sound" to listOfNotNull(if (s.sampleRate > 0) "${s.sampleRate / 1000.0} kHz" else null, if (s.kbps > 0) "${s.kbps} kbps" else null, when (s.channels) { 0 -> null; 1 -> "mono"; 2 -> "stereo"; else -> "${s.channels} channels" }).joinToString(", "),
            "Size" to (if (s.size > 0) "%.1f MB".format(s.size / 1048576.0) else ""), "Played" to "${s.plays} times", "Last played" to (if (s.lastPlayed > 0) day.format(Date(s.lastPlayed * 1000)) else "Never"),
            "Added" to day.format(Date(s.added * 1000)), "File" to s.name, "Where" to (if (s.stream) s.uri else Uri(s.folder))).filter { it.second.isNotEmpty() }
    } }
    fun audioInfo() { over = Over.Facts("What the sound goes through") {
        val n = Core.now
        val u = Native.ask(Do.Score)
        val quality = u.i(); val work = u.i()
        val lost = u.list { i() to s() }; val busy = u.list { i() to s() }
        (if (n.song > 0) listOf("Quality" to "$quality of 100") + lost.map { (p, w) -> "-$p" to w } + listOf("Work" to if (work == 0) "None" else "$work, ${if (work < 10) "light" else if (work < 25) "medium" else "heavy"}") + busy.map { (p, w) -> "+$p" to w } else emptyList()) + listOf("File" to n.format, "Decoder" to n.codec, "Sound engine" to (if (n.engineRate > 0) "${n.engineRate / 1000.0} kHz, 64 bit" else ""), "Rate conversion" to (if (n.resampling) "${n.fileRate / 1000.0} to ${n.engineRate / 1000.0} kHz" else "None"),
            "Equalizer" to (if (n.untouched) "Passed by, untouched sound is on" else if (eq.tone?.on(K.Power) == true) "On" else "Off"), "Loudness change" to (if (n.gainDb != 0.0) "%+.1f dB".format(n.gainDb) else "None"),
            "Driver" to n.driver, "Device" to n.device, "USB" to n.outputNote, "Sent to the phone as" to (if (n.deviceRate > 0) "${n.deviceRate / 1000.0} kHz, ${n.deviceFormat}" else ""), "Buffer" to (if (n.bufferFrames > 0) "${n.bufferFrames} frames" else ""),
            "Delay" to (if (n.latencySec > 0) "${(n.latencySec * 1000).toInt()} ms" else ""), "Times the sound ran dry" to "${n.gaps}").filter { it.second.isNotEmpty() }
    } }
    /** Loads a correction, and ties it to the headphones that are connected now. */
    fun usePhone(p: Core.Phone, tie: Boolean) = Core.go {
        val name = Core.io {
            val sliders = !Tone(Native.ask(Do.Knobs)).on(K.Parametric) && !tie
            Native.ask(Do.PhonesUse, Pack().i(p.index).i(sliders).i(!tie)).s().also { if (tie) Native.ask(Do.Assign, Pack().i(1).s(Core.device.id).s(it)) }
        }
        eq.read()
        Core.message = "Using $name"
    }
    fun sleepMenu() {
        val n = Core.now
        menu("Stop the music", if (n.sleepSec > 0) "${clock(n.sleepSec * 1000L)} left" else if (n.sleepAfterSong) "After this song" else "",
            if (n.sleepSec > 0 || n.sleepAfterSong) Choice("Never mind") { Core.sleep(0, false) } else null,
            Choice("After this song") { Core.sleep(1, true) },
            *listOf(15, 30, 45, 60, 90, 120).map { m -> Choice("In $m minutes") { Core.sleep(m * 60, false) } }.toTypedArray(),
            Choice("Another time") { ask("Minutes", "20", true, "Start") { t -> t.toDoubleOrNull()?.let { m -> Core.sleep((m * 60).toInt(), false) } } },
            Choice("Another time, and finish the song") { ask("Minutes", "20", true, "Start") { t -> t.toDoubleOrNull()?.let { m -> Core.sleep((m * 60).toInt(), true) } } })
    }

    val player = object : PlayerActions {
        override fun playPause() { Core.playPause() }
        override fun next() { Core.next() }
        override fun previous() { Core.previous() }
        override fun nextGroup() { Core.nextList() }
        override fun previousGroup() { Core.previousList() }
        override fun seek(to: Float) { Core.seek((to * Core.now.lengthMs).toLong()) }
        override fun rate(r: Rate) { Core.song?.let { Core.like(it.id, when (r) { Rate.None -> 0; Rate.Like -> 1; Rate.Dislike -> -1 }) } }
        override fun stars(n: Int) { Core.song?.let { Core.change(Do.Stars, Pack().l(it.id).i(n)) } }
        override fun sleep() = sleepMenu()
        override fun repeat() = menu("When it ends", "", *RepeatMode.entries.map { m -> Choice(m.title, on = m == Core.now.repeat) { Core.repeat(m) } }.toTypedArray())
        override fun shuffle() = menu("Shuffle", "", *ShuffleMode.entries.map { m -> Choice(m.title, on = m == Core.now.shuffle) { Core.shuffle(m) } }.toTypedArray())
        override fun lyrics() { if (Core.song != null) go(Place.Lyrics) }
        override fun songMenu() { val s = Core.song ?: return; menu(s.title, s.artist, Choice("Bookmark this place", clock(Core.now.positionMs)) { Core.change(Do.Bookmark, Pack().l(s.id).l(Core.now.positionMs).s("").l(System.currentTimeMillis() / 1000), "Bookmark made") },
            Choice("Back 10 seconds") { Core.skip(-10_000) }, Choice("Forward 10 seconds") { Core.skip(10_000) }, Choice("More about this song") { songMenu(s) }) }
        override fun audioInfo() = this@Screens.audioInfo()
        private fun touched(n: Int) { when (n) { 1 -> lyrics(); 2 -> songMenu(); 3 -> audioInfo(); 4 -> playPause() } }
        override fun visuals() {
            val e = here == Place.Eq && eq.state().page != EqPage.Eq // its picture is on the first page
            if (e) eq.page(EqPage.Eq)
            if (!e || !Visuals.on) Visuals.turn(host, !Visuals.on)
        }
        override fun coverTap() = touched(Core.num("look.tap"))
        override fun coverHold() = touched(Core.num("look.hold"))
        override fun tab(t: Tab) = this@Screens.tab(t)
    }
}
private fun Uri(s: String) = android.net.Uri.decode(s).substringAfterLast("document/")
fun folderName(uri: String): String = android.net.Uri.decode(uri).trimEnd('/').substringAfterLast('/').substringAfterLast(':').ifEmpty { "Storage" }

/** Today's line. Looked at again every few seconds while the app is on the screen, so midnight changes it. */
object Day {
    var quote by mutableStateOf("")
    fun look(c: android.content.Context) {
        val zone = java.time.ZoneId.systemDefault()
        val first = java.time.Instant.ofEpochMilli(c.packageManager.getPackageInfo(c.packageName, 0).firstInstallTime).atZone(zone).toLocalDate()
        quote = Quotes.of(first, java.time.LocalDate.now(zone))
    }
}

fun playerState(): PlayerState {
    val n = Core.now
    val s = Core.song
    val row = s?.row()?.let { r -> if (s.stream && n.streamTitle.isNotEmpty()) r.copy(title = n.streamTitle, artist = n.station.ifEmpty { s.title }) else r }
    return PlayerState(row, n.sounding, n.positionMs, if (n.lengthMs > 0) n.lengthMs else s?.lengthMs ?: 0, n.format, Core.shape, when (s?.liked) { 1 -> Rate.Like; -1 -> Rate.Dislike; else -> Rate.None },
        visuals = Visuals.on, hasVisuals = true, moving = Visuals.on && Visuals.view().shown, sleep = if (n.sleepSec >= 0) clock(n.sleepSec * 1000L) else if (n.sleepAfterSong) "Last song" else null,
        repeat = n.repeat.short, repeatOn = n.repeat != RepeatMode.ListThenStop, shuffle = n.shuffle.short, shuffleOn = n.shuffle != ShuffleMode.Off, count = if (Core.on("look.count") && n.count > 0) "${n.place + 1} of ${n.count}" else "", swipe = Core.on("look.swipe"), line = Core.on("look.line"), rateStyle = Core.num("look.rate"), stars = s?.stars ?: 0, quote = if (Core.on("look.quote")) Day.quote else "")
}

@Composable
private fun art(key: String?, small: Boolean): ImageBitmap? {
    if (key == null) return null
    val b by produceState<Bitmap?>(null, key, small) { value = null; value = Core.io { Core.cover(key, small) } }
    return remember(b) { b?.asImageBitmap() }
}

/** The strongest color in a picture: colorful spots count more than gray ones. */
@Composable
private fun coverColor(b: ImageBitmap?): Color? = remember(b) {
    if (b == null) return@remember null
    val p = Bitmap.createScaledBitmap(b.asAndroidBitmap(), 24, 24, true)
    val hsv = FloatArray(3); val sum = DoubleArray(4)
    for (i in 0 until 576) {
        val c = p.getPixel(i % 24, i / 24)
        android.graphics.Color.colorToHSV(c, hsv)
        val w = hsv[1] * hsv[2] + .01
        sum[0] += w * android.graphics.Color.red(c); sum[1] += w * android.graphics.Color.green(c); sum[2] += w * android.graphics.Color.blue(c); sum[3] += w
    }
    Color((sum[0] / sum[3] / 255).toFloat(), (sum[1] / sum[3] / 255).toFloat(), (sum[2] / sum[3] / 255).toFloat())
}

@Composable
fun App(host: MainActivity) {
    val x = remember { Screens(host) }
    val dark = isSystemInDarkTheme()
    var look by remember { mutableStateOf("") }
    LaunchedEffect(Core.ready, x.here, x.over) { if (Core.ready) look = Core.io { Core.get("skin") } }
    val skin = if (look == "light" || (look == "phone" && !dark)) LightSkin else DarkSkin
    LaunchedEffect(Unit) {
        // The phone's own clock and buttons sit on the black behind the armor.
        val bars = SystemBarStyle.dark(android.graphics.Color.TRANSPARENT)
        host.enableEdgeToEdge(bars, bars)
    }
    LaunchedEffect(Core.opened) { if (Core.opened > 0) { x.over = null; x.go(Place.Player) } } // a file from another app
    val live = LocalLifecycleOwner.current
    LaunchedEffect(Core.ready) { if (Core.ready) live.repeatOnLifecycle(Lifecycle.State.STARTED) { Core.refresh(); while (true) { if (Core.now.sounding || Core.now.sleepSec >= 0) Core.tick(); delay(200) } } }
    LaunchedEffect(Unit) { live.repeatOnLifecycle(Lifecycle.State.STARTED) { while (true) { Day.look(host); delay(10_000) } } }
    val awake = Core.num("look.awake")
    val watching = Visuals.on && Core.now.sounding && Core.on("vis.awake") && (x.here == Place.Player || x.here == Place.Eq)
    LaunchedEffect(x.here, awake, watching) { if (watching || (x.here == Place.Lyrics && Core.on("lyrics.awake")) || awake == 2 || (awake == 1 && x.here == Place.Player)) host.window.addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON) else host.window.clearFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON) }
    val turn = Core.num("look.turn")
    LaunchedEffect(turn) { host.requestedOrientation = when (turn) { 1 -> ActivityInfo.SCREEN_ORIENTATION_USER_PORTRAIT; 2 -> ActivityInfo.SCREEN_ORIENTATION_USER_LANDSCAPE; else -> ActivityInfo.SCREEN_ORIENTATION_UNSPECIFIED } }
    val lock = Core.on("look.lock")
    @Suppress("DEPRECATION") LaunchedEffect(lock) {
        if (android.os.Build.VERSION.SDK_INT >= 27) host.setShowWhenLocked(lock)
        else if (lock) host.window.addFlags(WindowManager.LayoutParams.FLAG_SHOW_WHEN_LOCKED) else host.window.clearFlags(WindowManager.LayoutParams.FLAG_SHOW_WHEN_LOCKED)
    }
    val full = Core.on("look.full")
    val covered = Visuals.on && Visuals.full && x.over == null && (x.here == Place.Player || x.here == Place.Eq)
    LaunchedEffect(full, covered) { androidx.core.view.WindowCompat.getInsetsController(host.window, host.window.decorView).run {
        systemBarsBehavior = androidx.core.view.WindowInsetsControllerCompat.BEHAVIOR_SHOW_TRANSIENT_BARS_BY_SWIPE
        val bar = androidx.core.view.WindowInsetsCompat.Type.statusBars()
        val low = androidx.core.view.WindowInsetsCompat.Type.navigationBars()
        if (full || covered) hide(bar) else show(bar)
        if (covered) hide(low) else show(low)
    } }
    LaunchedEffect(Core.ready) { if (Core.ready && !x.begun) { x.begun = true; if (Core.num("look.start") == 1 && x.here == Place.Player) x.tab(Tab.Library) } }
    val size = Core.num("look.size").coerceIn(70, 150) / 100f
    val real = LocalDensity.current
    val device = Core.device
    LaunchedEffect(device.id, Core.phones) {
        // New headphones the phone knows by name: offer their correction, once.
        if (device.kind != 0 && device.kind != 2 && device.kind != 3 || Core.phones == null || !Core.on("phone.suggest")) return@LaunchedEffect
        val v = Core.io { if (Core.get("phones.${device.id}").isNotEmpty() || Native.ask(Do.Assigned, Pack().i(1).s(device.id)).s().isNotEmpty()) emptyList() else Core.phones(Do.PhonesSuggest, device.name).take(5) }
        if (v.isEmpty()) return@LaunchedEffect
        Core.set("phones.${device.id}", "asked")
        val same = v.size > 1 && v.all { it.name == v[0].name } // then only who measured them tells the lines apart
        x.menu("Correct the sound of ${device.name}?", "Evens out what these headphones add to the sound, only while they are connected." + (if (same) " Each line is the same headphones, measured by someone else. Pick one and listen." else "") + " Change it later: Menu, Headphone corrections.",
            *v.map { p -> if (same) Choice("Measured by ${p.source}", p.rig) { x.usePhone(p, true) } else Choice(p.name, "Measured by ${p.source}, ${p.rig}") { x.usePhone(p, true) } }.toTypedArray(), Choice("No thanks", "Leave the sound as it is") {})
    }
    // It closed by itself last time: say why, and let the listener pass it on.
    LaunchedEffect(Unit) {
        val why = Core.io { try { Trouble.last(host) } catch (_: java.io.IOException) { null } } ?: return@LaunchedEffect
        x.over = Over.Own("The player closed by itself") { close ->
            Txt("Sorry. This is why, in words for the person who fixes it. Send it with Share, or take a picture of this page.", body(14, LocalSkin.current.text), Modifier.padding(horizontal = 14.dp), 4)
            Glass(Modifier.fillMaxWidth().padding(top = 10.dp).weight(1f, false)) { Column(Modifier.verticalScroll(rememberScrollState()).padding(12.dp)) { Txt(why, body(10, LocalSkin.current.text), lines = 400) } }
            Row(Modifier.padding(top = 10.dp), Arrangement.spacedBy(6.dp)) {
                Push("Close", close, Modifier.weight(1f))
                Push("Share", { host.shareText(why) }, Modifier.weight(1f), Look.Filled)
            }
        }
    }
    // The first visit to a page says what is not plain to see. Each once.
    LaunchedEffect(x.here, Core.ready, x.over == null, covered) {
        if (!Core.ready || covered || x.over != null || !Core.on("look.tips")) return@LaunchedEffect
        delay(400)
        if (x.over == null) tipFor(x.here)?.let { (name, tip) -> if (x.newTip(name)) x.over = tip(x) }
    }
    CompositionLocalProvider(LocalDensity provides Density(real.density * size, real.fontScale), LocalLine provides Core.num("list.size").coerceIn(0, 2), LocalArt provides { k, small -> art(k, small) }) {
        // The metal is always dark. Light turns the glass light: lists, screens and pages.
        val tint = if (x.here == Place.Player && Core.ready && Core.on("look.color")) coverColor(art(Core.song?.row()?.art, true)) else null
        Visuals.Keeper(host)
        ArmorFrame(cover = if (!covered) null else { { VisualFull(Visuals.view(), Visuals); Said(true) } }, glass = if (tint == null) skin else skin.copy(panel = lerp(skin.panel, tint, .34f), well = lerp(skin.well, tint, .26f))) {
            BackHandler(x.trail.size > 1) { x.back() }
            val open = { x.go(Place.Player) }
            val broken = Core.broken
            if (broken != null) BasicTextBlock("The player could not start: $broken", Modifier.padding(24.dp))
            else if (Core.ready) when (val at = x.here) {
                Place.Player -> PlayerScreen(playerState().copy(keys = x.playerKeys()), x.player, visualKeys(), if (Visuals.on) ({ m -> VisualWindow(Visuals.view(), Visuals, m) }) else null)
                Place.Eq -> EqPlace(x, open)
                Place.Search -> SearchPlace(x, open)
                Place.Menu -> MenuPlace(x, open)
                Place.Folders -> FoldersPlace(x, open)
                Place.Lyrics -> LyricsPlace(x, open)
                Place.Phones -> PhonesPlace(x, open)
                Place.Lists -> ListsPlace(x, open)
                Place.Backup -> BackupPlace(x, open)
                Place.Find -> FindPlace(x, open)
                Place.Keys -> KeysPlace(x, open)
                Place.Wall -> WallPlace(x, open)
                Place.LeftOut -> LeftOutPlace(x, open)
                is Place.Voted -> key(at) { VotedPlace(x, at.liked, open) }
                is Place.Check -> key(at) { AnalysisPlace(x, at.song, open) }
                is Place.Tags -> key(at) { TagsPlace(x, at.songs, open) }
                is Place.Settings -> SettingsPlace(x, at.page, open)
                is Place.Library -> key(at) { if (at.kind == Kind.Bookmarks) MarksPlace(x, open) else LibraryPlace(x, at, open) }
            }
            x.over?.let { o -> Overlay(o) { if (x.over === o) x.over = null } }
            Said(x.here == Place.Player) // its buttons are below, so say it above them
        }
    }
}

/** A short message over the page. */
@Composable
private fun BoxScope.Said(top: Boolean) {
    Core.message?.let { m ->
        LaunchedEffect(m) { delay(4500); if (Core.message == m) Core.message = null }
        Glass(Modifier.align(if (top) Alignment.TopCenter else Alignment.BottomCenter).padding(start = 8.dp, end = 8.dp, top = 52.dp, bottom = 132.dp).clickable { Core.message = null }.semantics { liveRegion = LiveRegionMode.Polite }, LocalArmor.current.rimScreen, 40) {
            Txt(m, body(14, LocalSkin.current.text, FontWeight.Medium), Modifier.padding(horizontal = 16.dp, vertical = 12.dp), lines = 4)
        }
    }
}
private fun visualKeys(): (@Composable () -> Unit)? = if (Visuals.on) ({ VisualKeys(Visuals.view(), Visuals, false, Modifier.padding(top = 12.u)) }) else null

@Composable
private fun EqPlace(x: Screens, open: () -> Unit) {
    val live = LocalLifecycleOwner.current
    remember(Core.sound) { x.eq.read(); 0 }
    LaunchedEffect(Unit) { live.repeatOnLifecycle(Lifecycle.State.STARTED) { x.eq.watch() } }
    EqScreen(x.eq.state(), x.eq, playerState(), x.player, open, visualKeys(), if (Visuals.on) ({ m -> VisualWindow(Visuals.view(), Visuals, m) }) else null) { p -> if (p == EqPage.Knobs) TonePage(x.eq) else ReverbPage(x.eq) { x.over = it } }
}

private fun line(k: Kind, g: Group) = GroupLine(g.key, g.title.ifEmpty { if (k == Kind.Year) "No year" else "Unknown" },
    listOf(g.subtitle, if (g.groups > 0) "${g.groups} folders" else "", Core.songs(g.songs), if (g.year > 0 && k == Kind.Album) "${g.year}" else "").filter { it.isNotEmpty() }.joinToString(", "),
    if (g.coverSong > 0) g.coverSong.toString() else null, k == Kind.Folder || k == Kind.FolderTree)

@Composable
private fun LibraryPlace(x: Screens, at: Place.Library, open: () -> Unit) {
    val k = at.kind
    val listing = k.group && at.key == null
    val albums = at.key != null && k in listOf(Kind.Artist, Kind.AlbumArtist, Kind.Genre, Kind.Composer, Kind.Year) && Core.on("list.albums")
    val lineKind = if (albums) Kind.Album else k
    val (sort, down) = x.sort(k)
    val (by, byDown) = x.groupSort(k)
    val chips = x.chips
    val ref = ListRef(k, at.key ?: "", at.search, sort, down)
    var rows by remember { mutableStateOf<Rows?>(null) }
    var lines by remember { mutableStateOf<List<Group>?>(null) }
    var roots by remember { mutableIntStateOf(1) }
    val named = Core.on("list.unknown") || k == Kind.Folder || k == Kind.FolderTree || k == Kind.Playlist
    LaunchedEffect(Core.lists, ref, by, byDown, albums, named) {
        Core.guarded {
            roots = Core.io { Core.roots().size }
            lines = Core.io { if (k == Kind.FolderTree) Core.foldersIn(at.key ?: "") else if (listing) Core.groups(k, "", by.ordinal, byDown) else if (albums) Core.albumsOf(k, at.key ?: "") else emptyList() }
            if (!named) lines = lines?.filter { it.title.isNotEmpty() }
            // A folder in the tree shows only its own songs; the ones below are behind their folders.
            val new = if (listing) LongArray(0) else Core.io { Core.ids(if (k == Kind.FolderTree) ref.copy(kind = Kind.Folder) else ref) }
            // The list changed under what is picked: the same songs stay picked, wherever they are now.
            rows?.ids?.let { old -> if (x.picked.isNotEmpty() && !old.contentEquals(new)) x.picked = samePicks(old, new, x.picked) }
            rows = Rows(new)
        }
    }
    val r = rows; val g = lines
    val top = at.key == null
    val playRef = if (k == Kind.FolderTree) ref else ref
    val lettersFor = if (listing && k != Kind.FolderTree) by == GroupSort.Title && !byDown && k != Kind.Year else !listing && !down && (sort == Sort.Title || sort == Sort.Natural && k == Kind.AllSongs)
    val state = LibraryState(
        title = if (!top) at.title else if (k in chips) "Library" else k.title, back = !top || k !in chips,
        detail = if (r == null || (top && k in chips)) "" else listOf(if (r.ids.isNotEmpty()) Core.songs(r.ids.size) else "", if (!g.isNullOrEmpty()) if (albums) (if (g.size == 1) "1 album" else "${g.size} albums") else "${g.size} folders" else "").filter { it.isNotEmpty() }.joinToString(", "),
        groups = if (top && k in chips) chips.map(::chip) else emptyList(), group = chips.indexOf(k), covers = x.covers(k), letters = lettersFor && (listing || g.isNullOrEmpty()),
        lines = g?.map { line(lineKind, it) } ?: emptyList(), count = r?.ids?.size ?: 0, row = { i -> r?.song(i)?.line() }, playingId = Core.now.song.takeIf { it > 0 }, picked = x.picked, picking = x.picking,
        empty = if (r == null || g == null) "" else if (roots == 0 && k != Kind.Streams && k != Kind.Playlist) "No music here yet. Tap \"Folders and list options\", then \"Music folders\", and show the app where your songs are."
            else when (k) { Kind.Queue -> "The queue is empty. Add songs from the menu next to any song."; Kind.Playlist -> "No playlists yet. Make one under \"Folders and list options\"."; Kind.Streams -> "No stations yet. Add one under \"Folders and list options\"."; else -> "Nothing here yet." },
        note = Core.scanning)
    val act = object : LibraryActions {
        override fun back() { x.back() }
        override fun group(i: Int) { x.trail.removeAll { it is Place.Library }; x.go(Place.Library(chips[i])) }
        override fun open(line: GroupLine) = x.go(Place.Library(lineKind, line.key, line.title))
        override fun lineMenu(line: GroupLine) {
            val list = ListRef(lineKind, line.key)
            fun songs(f: (List<Long>) -> Unit) = Core.go { f(Core.io { Core.ids(list).toList() }) }
            val id = if (k == Kind.Playlist) line.key.toLongOrNull() else null
            x.menu(line.title, line.detail, Choice("Play") { Core.playList(list) }, Choice("Play next") { songs { Core.enqueue(it, true) } }, Choice("Add to the queue") { songs { Core.enqueue(it, false) } }, Choice("Add to a playlist") { songs { x.addTo(it) } },
                if (id != null) Choice("Rename") { x.ask("New name", line.title) { n -> Core.change(Do.RenamePlaylist, Pack().l(id).s(n)) } } else null,
                if (id != null) Choice("Save as a file") { x.host.exportList(line.title, id) } else null,
                Choice("Put it on the home screen", "One tap there plays it") { x.host.shortcut(line.title, list) },
                if (id != null) Choice("Remove songs that are in it twice") { Core.go { val n = Core.io { Native.ask(Do.NoDoubles, Pack().l(id)).i() }; Core.changed(); Core.message = "$n removed" } } else null,
                if (id != null) Choice("Delete this playlist", "The songs stay on the phone", alarm = true) { Core.change(Do.DropPlaylist, Pack().l(id)) } else null)
        }
        override fun play(i: Int, row: SongRow) { if (k == Kind.Queue) Core.playQueue(i) else tapped(playRef, row.id); if (Core.num("list.tap") == 1) x.go(Place.Player) }
        override fun rowMenu(i: Int, row: SongRow) { r?.song(i)?.let { x.songMenu(it, ref, i) } }
        override fun pick(i: Int) { x.picked = if (i in x.picked) x.picked - i else x.picked + i }
        override fun pickAll() { val n = r?.ids?.size ?: 0; x.picked = if (x.picked.size == n) emptySet() else (0 until n).toSet() }
        override fun select() { x.picking = !x.picking; x.picked = emptySet() }
        override suspend fun letter(c: Char): Int {
            if (c == '#') return 0
            val v = g ?: return 0
            if (v.isNotEmpty()) return v.indexOfFirst { first(it.title) >= c }.let { if (it < 0) v.size else it }
            return Core.io { Native.ask(Do.PlaceOf, Pack().s(ref.text()).i(c.code)).i() }
        }
        override fun shuffleAll() { if (Core.now.shuffle == ShuffleMode.Off || Core.now.shuffle == ShuffleMode.Everything) Core.shuffle(ShuffleMode.Songs); Core.playList(playRef) }
        override fun playAll() { if (k == Kind.Queue) Core.playQueue(0) else { Core.shuffle(ShuffleMode.Off); Core.playList(playRef) } }
        override fun pickedMenu() {
            val spots = x.picked.sorted(); if (r == null || spots.isEmpty()) return
            val ids = spots.map { r.ids[it] }
            val mine = if (k == Kind.Playlist) at.key?.toLongOrNull() else if (k == Kind.Queue) QUEUE else null
            fun done() { x.picking = false; x.picked = emptySet() }
            x.menu(Core.songs(ids.size), "", Choice("Play next") { Core.enqueue(ids, true); done() }, Choice("Add to the queue") { Core.enqueue(ids, false); done() }, Choice("Add to a playlist") { x.addTo(ids); done() },
                Choice("Like") { ids.forEach { Core.like(it, 1) }; done() }, Choice("Share") { Core.go { val s = Core.io { Core.songs(ids) }; x.host.share(s) }; done() },
                Choice("Change their details", "Artist, album, genre, year, cover") { Core.go { val s = Core.io { Core.songs(ids) }.filter { !it.stream }; if (s.isNotEmpty()) x.go(Place.Tags(s)) } },
                if (spots.size > 1 && spots.last() - spots.first() >= spots.size) Choice("Pick everything in between", "From the first one picked to the last") { x.picked = (spots.first()..spots.last()).toSet() } else null,
                if (mine != null && sort == Sort.Natural && !down) Choice("Move to the top") { Core.change(Do.MoveItems, Pack().l(mine).list(spots).i(0)); done() } else null,
                if (mine != null && sort == Sort.Natural && !down) Choice("Remove from this list", alarm = true) { Core.change(Do.RemoveItems, Pack().l(mine).list(spots)); done() } else null,
                Choice("Delete from the phone", alarm = true) { Core.go { val s = Core.io { Core.songs(ids) }.filter { !it.stream }; if (s.isNotEmpty()) x.askDelete(s) }; done() })
        }
        override fun options() = x.menu(if (top) "Library" else at.title, "",
            if (top) Choice("Music folders", "Where your songs are") { x.go(Place.Folders) } else null,
            if (!listing) Choice("Sort by", sort.title + if (down) ", backwards" else "") { x.menu("Sort by", "", *Sort.entries.map { s -> Choice(s.title, on = s == sort) { x.sort(k, s, false) } }.toTypedArray(), Choice("Backwards", on = down) { x.sort(k, sort, !down) }) } else null,
            if (k == Kind.Playlist && !top && sort != Sort.Natural) Choice("Keep this order for good", "You can still move songs by hand after") { at.key?.toLongOrNull()?.let { id -> Core.change(Do.SortItems, Pack().l(id).i(sort.ordinal).i(down), "The playlist is in this order now"); x.sort(k, Sort.Natural, false) } } else null,
            if (listing && k != Kind.FolderTree) Choice("Sort by", by.title + if (byDown) ", backwards" else "") { x.menu("Sort by", "", *GroupSort.entries.map { s -> Choice(s.title, on = s == by) { x.groupSort(k, s, false) } }.toTypedArray(), Choice("Backwards", on = byDown) { x.groupSort(k, by, !byDown) }) } else null,
            if (listing && k != Kind.FolderTree && k != Kind.Folder) Choice("Big covers", if (x.covers(k)) "On" else "Off") { x.covers(k, !x.covers(k)) } else null,
            if (top) Choice("More lists") { x.menu("More lists", "", *AllLists.filter { it !in chips }.map { m -> Choice(m.title) { x.go(Place.Library(m)) } }.toTypedArray(), Choice("Choose the buttons", "Which lists get a button at the top") { x.go(Place.Lists) }) } else null,
            if (k == Kind.Playlist && top) Choice("New playlist") { x.newPlaylist(emptyList()) } else null,
            if (k == Kind.Playlist && top) Choice("Open playlist files", "One or more") { x.host.pickList() } else null,
            if (k == Kind.Playlist && top) Choice("Save every playlist as a file", "Into a folder you pick") { x.host.exportAll() } else null,
            if (k == Kind.Streams) Choice("Add a station") { x.station() } else null,
            if (k == Kind.Queue && state.count > 0) Choice("Empty the queue", alarm = true) { Core.change(Do.RemoveItems, Pack().l(QUEUE).list(List(state.count) { it })) } else null,
            if (top) Choice("Look for new songs") { Core.scan(false, tell = true) } else null)
    }
    LibraryScreen(state, act, playerState(), x.player, open)
}
/** The picked places after a list changed. A list that can hold a song twice can not tell which one was meant, so there nothing stays picked. */
fun samePicks(old: LongArray, new: LongArray, picked: Set<Int>): Set<Int> {
    if (old.toSet().size != old.size || new.toSet().size != new.size) return emptySet()
    val songs = picked.mapNotNull { old.getOrNull(it) }.toSet()
    return new.indices.filter { new[it] in songs }.toSet()
}
private fun tapped(l: ListRef, song: Long) { if (Core.num("list.tap") == 2) Core.enqueue(listOf(song), false) else Core.playList(l, song) }
/** The letter a name is found under, the way the lists are sorted. */
private fun first(name: String): Char {
    var n = java.text.Normalizer.normalize(name.trimStart(' ', '\t', '"', '\'', '(', '[', '.'), java.text.Normalizer.Form.NFD).lowercase()
    if (!Core.on("lib.articles")) n = listOf("the ", "a ", "an ").firstOrNull { n.startsWith(it) && n.length > it.length }?.let { n.substring(it.length) } ?: n
    return n.firstOrNull()?.uppercaseChar() ?: ' '
}

@Composable
private fun SearchPlace(x: Screens, open: () -> Unit) {
    var text by remember { mutableStateOf(TextFieldValue(lastSearch)) }
    var rows by remember { mutableStateOf(Rows(LongArray(0))) }
    var groups by remember { mutableStateOf(emptyList<Pair<Kind, Group>>()) }
    var looked by remember { mutableStateOf("") }
    val q = text.text.trim()
    LaunchedEffect(q, Core.lists) {
        lastSearch = q
        delay(120)
        if (q.isEmpty()) { rows = Rows(LongArray(0)); groups = emptyList(); return@LaunchedEffect }
        Core.guarded {
            groups = Core.io { listOf(Kind.Artist to "artists", Kind.Album to "albums", Kind.Playlist to "playlists", Kind.Folder to "folders", Kind.Genre to "genres", Kind.Composer to "composers").filter { Core.on("search.${it.second}") }.map { it.first }.flatMap { k -> Core.groups(k, q).take(4).map { k to it } } }
            rows = Rows(Core.io { Core.ids(ListRef(search = q)) })
            looked = q
        }
    }
    val s = LocalGlass.current
    val keys = androidx.compose.ui.platform.LocalSoftwareKeyboardController.current
    fun chose() { x.searched(q); keys?.hide() }
    Page("Search", null, Tab.Search, playerState(), x.player, open, if (q.isNotEmpty() && rows.ids.isNotEmpty()) "Play all" to { chose(); Core.playList(ListRef(search = q)); Unit } else null, top = { Field(text, { text = it }, "Search songs, artists, albums, folders", focus = q.isEmpty(), hint = "Songs, artists, albums, folders") }) {
        val act = object : LibraryActions {
            override fun open(line: GroupLine) { chose(); val k = Kind.entries[line.key.substringBefore('|').toInt()]; x.go(Place.Library(k, line.key.substringAfter('|'), line.title)) }
            override fun lineMenu(line: GroupLine) { val k = Kind.entries[line.key.substringBefore('|').toInt()]; val l = ListRef(k, line.key.substringAfter('|')); x.menu(line.title, line.detail, Choice("Play") { Core.playList(l) }, Choice("Add to the queue") { Core.go { Core.enqueue(Core.io { Core.ids(l).toList() }, false) } }) }
        }
        LazyColumn(Modifier.weight(1f)) {
            items(groups) { (k, g) -> GroupRowLine(line(k, g).let { it.copy(key = "${k.ordinal}|${g.key}", detail = "${k.title.trimEnd('s')}, ${it.detail}") }, act) }
            if (looked == q && rows.ids.size > 1) item { MenuRow("Select from these songs", "All ${rows.ids.size}, or the ones you tap") { chose(); x.go(Place.Library(Kind.AllSongs, "", "\"$q\"", q)); x.picking = true } }
            items(rows.ids.size) { i ->
                val song = rows.song(i)
                if (song == null) Spacer(Modifier.height(56.dp)) else SongLine(song.line(), song.id == Core.now.song, null, { chose(); tapped(ListRef(search = q), song.id); if (Core.num("list.tap") == 1) x.go(Place.Player) }, { x.songMenu(song) })
            }
            if (q.isEmpty() && x.searched.isNotEmpty()) {
                items(x.searched) { w -> MenuRow(w) { text = TextFieldValue(w, androidx.compose.ui.text.TextRange(w.length)) } }
                item { MenuRow("Forget these searches") { x.forgetSearches() } }
            }
            if (q.isEmpty()) item { MenuRow("What to search") { keys?.hide(); x.go(Place.Settings("Search")) } }
            if (q.isNotEmpty() && looked == q && rows.ids.isEmpty() && groups.isEmpty()) item { Txt("Nothing found", body(15, s.soft), Modifier.padding(20.dp)) }
        }
    }
}
private var lastSearch = ""

@Composable
private fun MenuPlace(x: Screens, open: () -> Unit) {
    Page("Menu", null, Tab.Menu, playerState(), x.player, open, "Find" to { x.go(Place.Find) }) { MenuList(x) }
}

@Composable
private fun FindPlace(x: Screens, open: () -> Unit) {
    var text by remember { mutableStateOf(TextFieldValue(lastFind, androidx.compose.ui.text.TextRange(lastFind.length))) }
    val words = text.text.lowercase().split(' ').filter { it.isNotEmpty() }
    Page("Find a setting", { x.back() }, Tab.Menu, playerState(), x.player, open, top = { Field(text, { text = it; lastFind = it.text }, "Find a setting", focus = text.text.isEmpty(), hint = "A word, like headphones") }) {
        if (words.isNotEmpty()) FoundSettings(x, words) { x.looked(text.text) }
        else if (x.looked.isNotEmpty()) LazyColumn(Modifier.weight(1f)) {
            items(x.looked) { w -> MenuRow(w) { text = TextFieldValue(w, androidx.compose.ui.text.TextRange(w.length)); lastFind = w } }
            item { MenuRow("Forget these searches") { x.forgetLooked() } }
        }
    }
}
private var lastFind = ""

/** Settings whose name, page, explanation or choices hold every word. They work right here. */
@Composable
private fun ColumnScope.FoundSettings(x: Screens, words: List<String>, chose: () -> Unit) {
    var all by remember { mutableStateOf(Core.settings()) }
    val found = all.filter { o -> "${o.title} ${o.page} ${o.help} ${o.choices.joinToString(" ")}".lowercase().let { t -> words.all { it in t } } }
    LazyColumn(Modifier.weight(1f)) {
        for ((page, list) in found.groupBy { it.page }) {
            item("page $page") { MenuRow(page, "Open this page") { chose(); x.go(Place.Settings(page)) } }
            items(list, key = { it.id }) { o -> SettingRow(x, o) { v -> chose(); Core.go { Core.setSetting(o.id, v).join(); all = Core.io { Core.settings() } } } }
        }
        if (found.isEmpty()) item { BasicTextBlock("No setting with those words", Modifier.padding(16.dp)) }
    }
}

@Composable
private fun ColumnScope.MenuList(x: Screens) {
    val pages = remember { Core.settings().map { it.page }.distinct() }
    LazyColumn(Modifier.weight(1f)) {
        item { MenuRow("Close the player", "Stops the music and ends the app. Your place is kept", { Icon(Icons.close, DarkSkin.warm, 24.dp) }) { Core.quit(x.host) } }
        item { MenuRow("Music folders", "Where your songs are") { x.go(Place.Folders) } }
        item { MenuRow("Look", when (Core.get("skin")) { "light" -> "Light glass"; "phone" -> "Like the phone"; else -> "Dark glass" }) {
            val now = Core.get("skin").ifEmpty { "dark" }
            x.menu("Look", "The metal stays. The glass behind the lists changes", *listOf("dark" to "Dark glass", "light" to "Light glass", "phone" to "Like the phone").map { (id, t) -> Choice(t, on = id == now) { Core.set("skin", id) } }.toTypedArray()) } }
        Core.phones?.let { n -> item { MenuRow("Headphone corrections", "$n models. Makes them sound even") { x.go(Place.Phones) } } }
        item { MenuRow("Buttons on the player", "Pick up to four") { x.go(Place.Keys) } }
        items(pages) { p -> MenuRow(p) { x.go(Place.Settings(p)) } }
        item { MenuRow("Show the tips again", "What is not plain to see, once on each page") { x.tipsAgain() } }
        item { MenuRow("Volume", "Of the phone, or of a USB DAC we play on") { x.volume() } }
        item { MenuRow("What the sound goes through", "File, engine, driver and device, live") { x.audioInfo() } }
        item { MenuRow("Backup", "Save your lists, likes, sound and settings in one file, or bring them back") { x.go(Place.Backup) } }
        item { MenuRow("Save your play counts", "As a table for a spreadsheet: every song, how often, when last, likes and stars") { x.host.saveStats() } }
        item { MenuRow("Headphone button history", "What your headphones sent, and what the player did") { x.over = Over.Facts("Headphone button history") { Buttons.lines() } } }
        item { MenuRow("Clear play counts and history") { x.menu("Clear play counts and history?", "Likes and stars stay", Choice("Clear them", alarm = true) { Core.change(Do.ResetStats, Pack(), "Cleared") }) } }
        item { MenuRow("About", "HEM Unleashed ${BuildConfig.VERSION_NAME}") { x.over = Over.Facts("HEM Unleashed") { listOf("Version" to BuildConfig.VERSION_NAME, "Last start" to com.hybridelitemafia.unleashed.player.ui.Armor.startedMs.let { if (it in 1..60_000) "%.2f seconds to the first picture".format(it / 1000.0) else "Not measured, the app was already running" }, "Made by" to "Hybrid Elite Mafia", "License" to "GPL, version 3 or later, for the code", "Artwork" to "Copyright 2026 Hybrid Elite Mafia, all rights reserved",
            "Built with" to "FFmpeg, TagLib, soxr, libopenmpt, SQLite, Kotlin, Jetpack Compose, and the Saira letters") } } }
    }
}

@Composable
private fun FoldersPlace(x: Screens, open: () -> Unit) = Page("Music folders", { x.back() }, Tab.Library, playerState(), x.player, open) {
    val s = LocalSkin.current
    val roots by produceState(emptyList<String>(), Core.lists) { value = Core.io { Core.roots() } }
    LazyColumn(Modifier.weight(1f)) {
        items(roots) { r -> MenuRow(if (r.startsWith("content:")) folderName(r) else "All music on this phone", Uri(r), { Icon(Icons.close, s.soft, 20.dp) }) {
            x.menu("Take this folder out?", "The files stay on the phone. Likes and counts come back if you add it again.", Choice("Take it out", alarm = true) { Core.setRoots(roots - r) }) } }
        item {
            Column(Modifier.padding(20.dp), verticalArrangement = Arrangement.spacedBy(10.dp)) {
                Push("Find all music on this phone", { x.host.findAll() }, Modifier.fillMaxWidth(), Look.Filled)
                Push("Add a folder", { x.host.pickFolder() }, Modifier.fillMaxWidth())
                if (roots.isNotEmpty()) {
                    if (Core.scanning == null) Push("Look for new songs", { Core.scan(false, tell = true) }, Modifier.fillMaxWidth()) else Push("Stop looking", { Core.stopScan() }, Modifier.fillMaxWidth())
                    if (Core.scanning == null) Push("Read every song again", { Core.scan(true) }, Modifier.fillMaxWidth())
                }
                Core.leftOut?.let { Core.leftOutWords(it) }?.let { if (it.isNotEmpty()) { Txt("Left out: $it. Change that in Menu, Library.", body(14, s.text), lines = 4); Push("See what is left out", { x.go(Place.LeftOut) }, Modifier.fillMaxWidth()) } }
                Txt(Core.scanning ?: "Add a folder also finds lyrics, playlists and CUE files. Finding all music sees only the songs.", body(14, if (Core.scanning != null) s.warm else s.soft), lines = 4)
            }
        }
    }
}

@Composable
private fun SettingsPlace(x: Screens, page: String, open: () -> Unit) = Page(page, { x.back() }, Tab.Menu, playerState(), x.player, open) {
    var output by remember { mutableIntStateOf(-1) } // below 0: every output
    var all by remember { mutableStateOf(Core.settings().filter { it.page == page }) }
    val s = LocalSkin.current
    fun put(o: Setting, v: String) = Core.go { Core.setSetting(o.id, v).join(); all = Core.io { Core.settings(output) }.filter { it.page == page } }
    fun pick(k: Int) = Core.go { all = Core.io { Core.settings(k) }.filter { it.page == page }; output = k }
    LazyColumn(Modifier.weight(1f)) {
        if (page == "Sound output") {
            fun name(k: Int) = if (k < 0) "Every output" else Core.kindNames[k].replaceFirstChar { it.uppercase() }
            item("which") { MenuRow("These are for", "Connected now: ${Core.device.name}", { Txt(name(output), body(14, s.accent, FontWeight.SemiBold), Modifier.widthIn(max = 170.dp), 2) }) {
                x.menu("Which output?", "One kind of output can have its own. What you leave alone there follows Every output", *listOf(-1, 0, 1, 2, 3, 5).map { k -> Choice(name(k), on = k == output) { pick(k) } }.toTypedArray()) } }
            if (output >= 0) item("reset") { MenuRow("Use the same as every output", "Clears what you chose for ${Core.kindNames[output]}") {
                val k = output
                Core.go { for (o in all) Core.setSetting(o.id, "").join(); pick(k); Core.message = "Cleared" } } }
        }
        if (page == "Widgets") item("styles") {
            val mine = remember { WidgetStyles(x) }; val now = mine.now(all)
            MenuRow("Your styles", "Keep how the widget looks now under a name, and bring it back later", { Txt(mine.all().firstOrNull { it.second == now }?.first ?: "", body(14, s.accent, FontWeight.SemiBold), Modifier.widthIn(max = 170.dp), 2) }) {
                widgetStyles(x, all) { all = it.filter { o -> o.page == page } }
            }
        }
        if (page == "Visuals") item("visuals") { Column { VisualRows(x) } }
        items(all, key = { it.id }) { o ->
            SettingRow(x, o) { put(o, it) }
        }
        val other = all.filter { it.value != it.standard }
        if (output < 0 && other.isNotEmpty()) item("standard") { MenuRow("Put this page back to standard", if (other.size == 1) "One setting is different" else "${other.size} settings are different") {
            x.menu("Put this page back to standard?", other.joinToString(", ") { it.title }, Choice("Put it back", alarm = true) {
                Core.go { for (o in other) Core.setSetting(o.id, o.standard).join(); all = Core.io { Core.settings() }.filter { it.page == page }; Core.message = "Back to standard" } }, Choice("Leave it") {}) } }
    }
}

/** The listener's own widget styles: a name, and what every widget setting was. Kept as lines of "name<tab>id=value;id=value". */
class WidgetStyles(private val x: Screens) {
    fun now(all: List<Setting>) = all.filter { it.page == "Widgets" }.associate { it.id to it.value }
    fun all(): List<Pair<String, Map<String, String>>> = x.keptText("widget.styles").split('\n').mapNotNull { l ->
        val (name, rest) = l.split('\t').takeIf { it.size == 2 } ?: return@mapNotNull null
        name to rest.split(';').mapNotNull { w -> w.split('=').takeIf { it.size == 2 }?.let { it[0] to it[1] } }.toMap()
    }
    private fun keep(v: List<Pair<String, Map<String, String>>>) = x.keep("widget.styles", v.joinToString("\n") { (n, m) -> n + "\t" + m.entries.joinToString(";") { "${it.key}=${it.value}" } })
    private fun clean(name: String) = name.replace(Regex("[\\t\\n\\r]+"), " ").trim().take(40)
    /** The same name again replaces the old one, in its place. */
    fun save(text: String, m: Map<String, String>): String? { val name = clean(text).ifEmpty { return null }; val v = all(); keep(if (v.any { it.first == name }) v.map { if (it.first == name) name to m else it } else v + (name to m)); return name }
    fun rename(old: String, text: String) { val new = clean(text).ifEmpty { return }; keep(all().filter { it.first != new || new == old }.map { if (it.first == old) new to it.second else it }) }
    fun remove(name: String) = keep(all().filter { it.first != name })
}

private fun widgetStyles(x: Screens, shown: List<Setting>, done: (List<Setting>) -> Unit) {
    val mine = WidgetStyles(x); val now = mine.now(shown); val kept = mine.all()
    fun again() = widgetStyles(x, shown, done)
    x.menu("Your widget styles", if (kept.isEmpty()) "None yet. Set the widget up the way you like it, then save it here" else "Tap one to use it", *(kept.map { (name, m) ->
        Choice(name, on = m == now) { Core.go {
            // Only what this copy of the player still knows, and only what is different.
            for (o in shown) { val v = m[o.id]; if (v != null && v != o.value) Core.setSetting(o.id, v).join() }
            done(Core.io { Core.settings() }); Core.message = "Using $name"
        } }
    } + Choice("Save how it looks now") {
        x.over = Over.Ask("Name this style", kept.firstOrNull { it.second == now }?.first ?: "") { t, _ -> mine.save(t, now)?.let { Core.message = "Saved $it" } }
    } + (if (kept.isEmpty()) emptyList() else listOf(
        Choice("Rename a style") { x.menu("Rename which?", "", *kept.map { (n, _) -> Choice(n) { x.over = Over.Ask("New name", n) { t, _ -> mine.rename(n, t); again() } } }.toTypedArray()) },
        Choice("Remove a style", alarm = true) { x.menu("Remove which?", "The widget itself stays as it is", *kept.map { (n, _) -> Choice(n, alarm = true) { mine.remove(n); again() } }.toTypedArray()) }))).toTypedArray())
}

@Composable
private fun SettingRow(x: Screens, o: Setting, put: (String) -> Unit) = Column { SettingLine(x, o, put); if (o.id == "lib.shortest" || o.id == "lib.music" || o.id == "lib.stems") ScanLine(x, o.id) }

/** Under the two settings that decide what is left out: how many that is now, and a scan right away when the setting was changed. */
@Composable
private fun ScanLine(x: Screens, id: String) {
    val s = LocalSkin.current
    val busy = Core.scanning
    Column(Modifier.fillMaxWidth().ruled().padding(horizontal = 14.dp, vertical = 8.dp)) {
        if (busy != null) Txt(busy, body(14, s.warm))
        else if (Core.scanDue(id)) Row(verticalAlignment = Alignment.CenterVertically) { Txt("Changed. Your lists follow at the next scan.", body(14, s.text), Modifier.weight(1f).padding(end = 8.dp), lines = 3); Push("Scan now", { Core.scan(false, tell = true) }, look = Look.Filled) }
        else Core.leftOut?.let { l -> val n = when (id) { "lib.shortest" -> l.short; "lib.music" -> l.other; else -> l.stems }
            if (n == 0) Txt("Nothing left out for this", body(13, s.soft)) else Row(verticalAlignment = Alignment.CenterVertically) { Txt("Left out for this: $n", body(13, s.soft), Modifier.weight(1f)); Push("See them", { x.go(Place.LeftOut) }) } }
    }
}
/** "2:30" or plain seconds. */
private fun seconds(t: String): Int? { val p = t.trim().split(':', '.', ',').map { it.trim().toIntOrNull() ?: return null }; return if (p.any { it < 0 || it > 100_000 }) null else when (p.size) { 1 -> p[0]; 2 -> p[0] * 60 + p[1]; else -> null } }

@Composable
private fun SettingLine(x: Screens, o: Setting, put: (String) -> Unit) {
    val s = LocalSkin.current
    val time = o.unit == "m:s"
    fun said(v: String) = if (time) clock((v.toDoubleOrNull() ?: 0.0).toLong() * 1000) else "$v ${o.unit}".trim()
    when (o.kind) {
        0 -> MenuRow(o.title, o.help, { Toggle(o.value == "1", o.title, { put(if (it) "1" else "0") }) }) { put(if (o.value == "1") "0" else "1") }
        1 -> MenuRow(o.title, o.help, { Txt(o.choices[o.value.toInt()], body(14, s.accent, FontWeight.SemiBold), Modifier.widthIn(max = 170.dp), 2) }) {
            x.menu(o.title, o.help, *o.choices.mapIndexed { i, c -> Choice(c, on = "$i" == o.value) { put("$i") } }.toTypedArray()) }
        2 -> { val dead = Visuals.dead(o.id); Column(Modifier.fillMaxWidth().ruled().padding(horizontal = 14.dp, vertical = 8.dp)) {
            val shown = said(o.value)
            Row(verticalAlignment = Alignment.CenterVertically) {
                Column(Modifier.weight(1f)) { Txt(o.title, body(16, s.text, FontWeight.Medium), lines = 2); if (o.help.isNotEmpty()) Txt(dead ?: o.help, body(13, s.soft), lines = 3) }
                Txt(shown, body(14, if (dead == null) s.accent else s.soft, FontWeight.SemiBold), Modifier.clickable(dead == null) { if (time) x.ask("${o.title}. 2:30 is two and a half minutes", shown, ok = "Set") { t -> seconds(t)?.let { put("$it") } ?: run { Core.message = "Write it like 2:30" } } else x.ask("${o.title}, ${o.unit}".trimEnd(' ', ','), o.value, true, "Set") { t -> put(t.replace(',', '.')) } }.padding(8.dp))
            }
            var drag by remember(o.value) { mutableStateOf<Float?>(null) }
            val at = drag ?: ((o.value.toDouble() - o.least) / (o.most - o.least)).toFloat()
            fun value(t: Float) = (Math.round((o.least + t * (o.most - o.least)) / o.step) * o.step).let { v -> if (v == Math.rint(v)) v.toLong().toString() else "%.2f".format(java.util.Locale.US, v) }
            LaunchedEffect(drag) { drag?.let { delay(150); put(value(it)) } }
            Slide(o.title, at, { if (Visuals.dead(o.id) == null) drag = it }, Modifier.fillMaxWidth().then(if (dead == null) Modifier else Modifier.alpha(.35f).semantics { disabled() }))
            if (o.value != o.standard) Push("Back to ${said(o.standard)}", { put(o.standard) })
        } }
        else -> MenuRow(o.title, o.help, { Txt(o.value.ifEmpty { "None" }, body(14, s.accent, FontWeight.SemiBold), Modifier.widthIn(max = 170.dp), 2) }) { x.ask(o.title, o.value) { put(it) } }
    }
}

@Composable
private fun LyricsPlace(x: Screens, open: () -> Unit) {
    val s = LocalGlass.current
    val song = Core.song
    val text by produceState<LyricsText?>(null, song?.id, Core.lists) { value = song?.let { Core.io { Core.lyrics(it.id) } } }
    var shift by remember(song?.id) { mutableLongStateOf(0) } // positive: the words come later
    LaunchedEffect(song?.id) { if (song != null) shift = Core.io { Core.get("lyrics.${song.id}") }.toLongOrNull() ?: 0 }
    fun move(by: Long) { if (song == null) return; shift = if (by == 0L) 0 else (shift + by).coerceIn(-10_000, 10_000); Core.set("lyrics.${song.id}", "$shift") }
    val list = rememberLazyListState()
    val synced = text?.synced == true
    Page(song?.title ?: "Lyrics", { x.back() }, Tab.Library, playerState(), x.player, open, "Options" to {
        val size = Core.num("lyrics.size")
        fun menu(): Unit = x.menu("Lyrics", if (synced && shift != 0L) "The words come ${"%.1f".format(kotlin.math.abs(shift) / 1000f)} s ${if (shift > 0) "later" else "earlier"}" else "",
            if (synced) Choice("Words earlier", "Half a second") { move(-500); menu() } else null, if (synced) Choice("Words later", "Half a second") { move(500); menu() } else null,
            if (synced) Choice("A touch earlier", "A tenth of a second") { move(-100); menu() } else null, if (synced) Choice("A touch later", "A tenth of a second") { move(100); menu() } else null,
            if (synced && shift != 0L) Choice("Back to the file's own timing") { move(0) } else null,
            if (size < 3) Choice("Bigger words") { Core.setSetting("lyrics.size", "${size + 1}") } else null, if (size > 0) Choice("Smaller words") { Core.setSetting("lyrics.size", "${size - 1}") } else null,
            Choice(if (Core.on("lyrics.middle")) "Words on the left" else "Words in the middle") { Core.setSetting("lyrics.middle", if (Core.on("lyrics.middle")) "0" else "1") },
            Choice("Look for the lyrics on the web") { song?.let { x.host.webSearch("${it.artist} ${it.title} lyrics") } },
            Choice("Write the lyrics into the song") { song?.let { x.go(Place.Tags(listOf(it))) } })
        menu()
    }) {
        val t = text
        if (t == null) return@Page
        if (t.lines.isEmpty()) return@Page BasicTextBlock("This song has no lyrics with it. The app shows lyrics saved inside the song, or an .lrc file with the same name next to it.", Modifier.padding(20.dp))
        val at = if (t.synced) t.lines.indexOfLast { it.first >= 0 && it.first + shift <= Core.now.positionMs } else -1
        LaunchedEffect(at) { if (at >= 0) list.animateScrollToItem(maxOf(0, at - 3)) }
        val size = listOf(16, 20, 26, 34)[Core.num("lyrics.size").coerceIn(0, 3)]
        LazyColumn(Modifier.weight(1f).fillMaxWidth(), list, contentPadding = PaddingValues(horizontal = 20.dp, vertical = 12.dp), horizontalAlignment = if (Core.on("lyrics.middle")) Alignment.CenterHorizontally else Alignment.Start) {
            itemsIndexed(t.lines) { i, (ms, words) -> Txt(words, body(size, if (!t.synced || i == at) s.text else s.idle, if (i == at) FontWeight.Bold else FontWeight.Medium, line = (size * 1.4f).sp).let { if (Core.on("lyrics.middle")) it.copy(textAlign = androidx.compose.ui.text.style.TextAlign.Center) else it },
                Modifier.fillMaxWidth().then(if (ms >= 0) Modifier.clickable { Core.seek(maxOf(0, ms + shift)) } else Modifier).padding(vertical = 5.dp), 6) }
        }
    }
}

@Composable
private fun PhonesPlace(x: Screens, open: () -> Unit) {
    var text by remember { mutableStateOf(TextFieldValue()) }
    Page("Headphone corrections", { x.back() }, Tab.Menu, playerState(), x.player, open, top = { Field(text, { text = it }, "Maker and model of your headphones", focus = true, hint = "Maker and model") }) { PhonesList(x, text.text.trim()) }
}

@Composable
private fun ColumnScope.PhonesList(x: Screens, q: String) {
    val keys = androidx.compose.ui.platform.LocalSoftwareKeyboardController.current
    val s = LocalSkin.current
    val name = Core.device.name; val known = Core.device.kind.let { it == 0 || it == 2 || it == 3 } // what is connected comes first, before a word is typed
    val found by produceState<List<Core.Phone>?>(null, q, name) { value = null; delay(100); value = Core.io { if (q.isNotEmpty()) Core.phones(Do.PhonesFind, q) else if (known) Core.phones(Do.PhonesSuggest, name) else emptyList() } }
    LazyColumn(Modifier.weight(1f)) {
        if (q.isEmpty()) item { BasicTextBlock("Type the maker and model of your headphones. The correction evens out their sound, and becomes one of your own presets, so you can change it.", Modifier.padding(horizontal = 20.dp, vertical = 8.dp)) }
        if (q.isEmpty() && found?.isNotEmpty() == true) item { Txt("Connected now: $name", body(14, s.accent, FontWeight.SemiBold), Modifier.padding(horizontal = 20.dp, vertical = 6.dp)) }
        items(found ?: emptyList(), key = { it.index }) { p -> MenuRow(p.name, "Measured by ${p.source}, ${p.rig}") {
            keys?.hide() // so that the buttons at the bottom are back
            val d = Core.device
            x.menu(p.name, "Measured by ${p.source}, ${p.rig}", if (d.kind == 0 || d.kind == 2 || d.kind == 3) Choice("Use it whenever ${d.name} is connected") { x.usePhone(p, true) } else null, Choice("Use it now") { x.usePhone(p, false) })
        } }
        if (q.isNotEmpty() && found?.isEmpty() == true) item { Txt("Nothing found", body(15, s.soft), Modifier.padding(20.dp)) }
    }
}

private val TagNames = listOf("Title", "Artist", "Album", "Album artist", "Composer", "Genre", "Year", "Track number", "Disc number", "Comment", "Lyrics")

/** Changes what is written inside the music files. With several songs, only the fields that are filled in change. */
@Composable
private fun TagsPlace(x: Screens, songs: List<Song>, open: () -> Unit) {
    val s = LocalGlass.current
    val one = songs.singleOrNull()
    var start by remember { mutableStateOf<List<String>?>(if (one == null) List(11) { "" } else null) }
    val now = remember { mutableStateMapOf<Int, TextFieldValue>() }
    var picture by remember { mutableStateOf<ByteArray?>(null) }
    var looking by remember { mutableStateOf(false) }
    val place = rememberLazyListState() // back from the search, the new cover is in view
    LaunchedEffect(Unit) { if (one != null) Core.go { start = Core.io { val u = Native.ask(Do.Tags, Pack().l(one.id)); List(11) { i -> if (i in 6..8) u.i().let { n -> if (n > 0) "$n" else "" } else u.s() } } } }
    val changed = start?.let { b -> now.filter { (i, v) -> v.text != b[i] } } ?: emptyMap()
    val some = changed.isNotEmpty() || picture != null
    Page(one?.title ?: Core.songs(songs.size), { x.back() }, Tab.Library, playerState(), x.player, open, if (some) "Save" to {
        val f = changed.mapValues { it.value.text.trim().toByteArray() } + (picture?.let { mapOf(11 to it) } ?: emptyMap())
        x.host.writeTags(songs, f) { if (x.here is Place.Tags) x.back() }
        Unit
    } else null) {
        val b = start ?: return@Page
        if (looking) {
            BackHandler { looking = false }
            fun word(i: Int, other: String) = (now[i]?.text ?: b[i]).ifEmpty { other }
            return@Page FindCover(word(2, songs[0].album), word(3, "").ifEmpty { word(1, songs[0].albumArtist.ifEmpty { songs[0].artist }) }) { picture = it; looking = false }
        }
        LazyColumn(Modifier.weight(1f), place) {
            if (one == null) item { BasicTextBlock("Only what you fill in changes, in all ${songs.size} songs.", Modifier.padding(horizontal = 20.dp)) }
            items(11) { i ->
                if (one == null && i in listOf(0, 7, 10)) return@items // these belong to one song
                Txt(TagNames[i], body(13, s.soft), Modifier.padding(start = 14.dp, top = 10.dp, bottom = 2.dp))
                Field(now[i] ?: TextFieldValue(b[i]), { now[i] = it }, TagNames[i], modifier = Modifier.padding(horizontal = 4.dp), number = i in 6..8, lines = if (i == 10) 8 else 1)
            }
            item {
                Column(Modifier.padding(20.dp), verticalArrangement = Arrangement.spacedBy(10.dp)) {
                    val p = picture
                    val seen = remember(p) { p?.takeIf { it.isNotEmpty() }?.let { android.graphics.BitmapFactory.decodeByteArray(it, 0, it.size)?.asImageBitmap() } }
                    if (seen != null) Image(seen, "New cover", Modifier.size(140.dp)) else if (p == null && one != null) Cover(one.id.toString(), Modifier.size(140.dp), small = false, rim = true) else if (p != null) Txt("The cover will be removed", body(14, s.warm))
                    Push("Pick a cover picture", { x.host.pickPicture { v -> if (v.size < 4 || !(v[0] == 0x89.toByte() || v[0] == 0xFF.toByte())) Core.message = "Pick a JPEG or PNG picture" else picture = v } }, Modifier.fillMaxWidth())
                    Push("Look for a cover on the web", { looking = true }, Modifier.fillMaxWidth())
                    Push("Remove the cover", { picture = ByteArray(0) }, Modifier.fillMaxWidth())
                }
            }
        }
    }
}

/** Asks the cover library for this album. Nothing is sent before the listener presses the button. */
@Composable
private fun ColumnScope.FindCover(album: String, artist: String, take: (ByteArray) -> Unit) {
    val s = LocalGlass.current
    var a by remember { mutableStateOf(TextFieldValue(album)) }
    var b by remember { mutableStateOf(TextFieldValue(artist)) }
    var finds by remember { mutableStateOf<List<CoverFinder.Find>?>(null) }
    var busy by remember { mutableStateOf("") }
    val small = remember { mutableStateMapOf<String, androidx.compose.ui.graphics.ImageBitmap?>() }
    val scope = rememberCoroutineScope()
    val keys = androidx.compose.ui.platform.LocalSoftwareKeyboardController.current
    suspend fun <T> ask(what: String, f: () -> T): T? {
        busy = what
        return try { Core.io(f) } catch (e: java.io.IOException) { Core.message = e.message?.takeIf { e::class.java == java.io.IOException::class.java || e is CoverFinder.Busy } ?: "No connection to the cover library"; null } finally { busy = "" }
    }
    LaunchedEffect(finds) { // one after the other, so the library is not flooded
        for (f in finds ?: return@LaunchedEffect) if (f.id !in small) small[f.id] = try { Core.io { CoverFinder.picture(f, 250)?.let { android.graphics.BitmapFactory.decodeByteArray(it, 0, it.size) } }?.asImageBitmap() } catch (_: java.io.IOException) { null }
    }
    LazyColumn(Modifier.weight(1f)) {
        item { Column(Modifier.padding(horizontal = 14.dp, vertical = 8.dp), verticalArrangement = Arrangement.spacedBy(6.dp)) {
            Field(a, { a = it }, "Album to look for", hint = "Album")
            Field(b, { b = it }, "Artist to look for", hint = "Artist")
            Push(busy.ifEmpty { "Look" }, { if (busy.isEmpty()) { keys?.hide(); scope.launch { small.clear(); finds = ask("Looking") { CoverFinder.find(a.text, b.text) } ?: finds } } }, Modifier.fillMaxWidth(), Look.Filled)
            Txt("Sends these two lines to MusicBrainz and the Cover Art Archive. They are free, and nothing else is sent.", body(13, s.soft), lines = 3)
        } }
        items(finds ?: emptyList(), key = { it.id }) { f ->
            val pic = small[f.id]
            Row(Modifier.fillMaxWidth().ruled().clickable(enabled = pic != null) {
                scope.launch { ask("Fetching") { CoverFinder.picture(f, 1200) ?: CoverFinder.picture(f, 500) }?.let(take) ?: run { if (Core.message == null) Core.message = "That picture could not be fetched" } }
            }.padding(horizontal = 14.dp, vertical = 8.dp), verticalAlignment = Alignment.CenterVertically) {
                Box(Modifier.size(84.dp).background(s.well), Alignment.Center) { if (pic != null) Image(pic, "Cover of ${f.title}", Modifier.fillMaxSize()) else Txt(if (f.id in small) "None" else "...", body(13, s.soft)) }
                Column(Modifier.weight(1f).padding(start = 12.dp)) { Txt(f.title, body(16, s.text, FontWeight.Medium), lines = 2); Txt(listOf(f.artist, f.year).filter { it.isNotEmpty() }.joinToString(", "), body(13, s.soft), lines = 2) }
            }
        }
        if (finds?.isEmpty() == true) item { BasicTextBlock("No album found. Try fewer words.", Modifier.padding(16.dp)) }
    }
}
