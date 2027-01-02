// HEM Unleashed. Copyright (C) 2026 Hybrid Elite Mafia. GPL-3.0-or-later.
package com.hybridelitemafia.unleashed.player

import android.content.Context
import android.content.Intent
import android.graphics.Bitmap
import android.graphics.BitmapFactory
import android.media.*
import android.os.Build
import android.os.SystemClock
import android.util.LruCache
import androidx.compose.runtime.*
import com.hybridelitemafia.unleashed.player.ui.*
import kotlinx.coroutines.*
import kotlinx.coroutines.flow.first
import kotlin.math.max

data class Song(
    val id: Long, val title: String, val artist: String, val album: String, val albumArtist: String, val composer: String, val genre: String,
    val year: Int, val track: Int, val disc: Int, val lengthMs: Long, val type: String, val liked: Int, val stars: Int, val plays: Int,
    val kbps: Int, val sampleRate: Int, val channels: Int, val size: Long, val added: Long, val lastPlayed: Long,
    val uri: String, val name: String, val folder: String, val coverUri: String, val lyricsUri: String, val stream: Boolean,
) {
    fun row() = SongRow(id, title, artist, album, lengthMs, if (stream) "Station" else type, id.toString(), stars)
    /** The way the listener wants songs to look in lists. */
    fun line() = row().let { r -> r.copy(title = (if (Core.on("list.number") && track > 0) "$track. " else "") + if (Core.on("list.file") && !stream) name.substringBeforeLast('.') else title, rating = if (Core.on("list.stars")) stars else 0) }
}

/** Same order as `Kind` in library.h. */
enum class Kind(val title: String, val group: Boolean = false) {
    AllSongs("All songs"), MostPlayed("Most played"), TopRated("Top rated"), LowRated("Low rated"), RecentlyPlayed("Recently played"),
    RecentlyAdded("Recently added"), Long("Long songs"), Queue("Queue"), Bookmarks("Bookmarks"), Streams("Streams"),
    Folder("Folders", true), FolderTree("Folder tree", true), Album("Albums", true), Artist("Artists", true), AlbumArtist("Album artists", true),
    Genre("Genres", true), Year("Years", true), Composer("Composers", true), Playlist("Playlists", true),
}
enum class Sort(val title: String) {
    Natural("The list's own order"), Title("Title"), FileName("File name"), Artist("Artist"), Album("Album"), TrackNumber("Track number"), Length("Length"), Year("Year"),
    Added("Date added"), Modified("Date changed"), LastPlayed("Last played"), Plays("Times played"), Rating("Rating"), FolderPath("Folder"),
}
data class ListRef(val kind: Kind = Kind.AllSongs, val key: String = "", val search: String = "", val sort: Sort = Sort.Natural, val down: Boolean = false) {
    private fun esc(s: String) = s.replace("\\", "\\\\").replace("\t", "\\t").replace("\n", "\\n").replace("\r", "\\r")
    fun text() = "${kind.ordinal}\t${sort.ordinal}\t${if (down) 1 else 0}\t${esc(key)}\t${esc(search)}"
}
/** Same order as `GroupSort` in library.h. */
enum class GroupSort(val title: String) { Title("Name"), Artist("Artist"), Year("Year"), Songs("Number of songs"), Length("Length"), Added("Date added") }
data class Group(val key: String, val title: String, val subtitle: String, val songs: Int, val groups: Int, val lengthMs: Long, val year: Int, val coverSong: Long)

enum class Play { Stopped, Loading, Playing, Paused }
enum class RepeatMode(val title: String, val short: String) {
    Advance("Every list, round and round", "Repeat all"), AllThenStop("Every list, then stop", "All, stop"), ListThenStop("This list, then stop", "Repeat"),
    List("This list again and again", "Repeat list"), Song("This song again and again", "Repeat song"), SongThenStop("This song, then stop", "One song"),
}
enum class ShuffleMode(val title: String, val short: String) {
    Off("Off", "Shuffle"), Songs("Songs, lists in order", "Songs"), Lists("Lists, songs in order", "Lists"), Both("Songs and lists", "Songs + lists"), Everything("The whole library", "Everything"),
}

class Now(u: Unpack = Unpack(ByteArray(0)), real: Boolean = false) {
    val song = if (real) u.l() else 0
    val play = Play.entries[if (real) u.i() else 0]
    val positionMs = if (real) u.l() else 0
    val lengthMs = if (real) u.l() else -1
    val format = if (real) u.s() else ""
    val list = if (real) u.s() else ""
    val place = if (real) u.i() else 0
    val count = if (real) u.i() else 0
    val queue = real && u.flag()
    val repeat = RepeatMode.entries[if (real) u.i() else 0]
    val shuffle = ShuffleMode.entries[if (real) u.i() else 0]
    val sleepSec = if (real) u.i() else -1
    val sleepAfterSong = real && u.flag()
    val streamTitle = if (real) u.s() else ""
    val station = if (real) u.s() else ""
    val serial = if (real) u.l() else 0
    val driver = if (real) u.s() else ""
    val device = if (real) u.s() else ""
    val outputNote = if (real) u.s() else ""
    val deviceRate = if (real) u.i() else 0
    val deviceFormat = if (real) u.s() else ""
    val engineRate = if (real) u.i() else 0
    val resampling = real && u.flag()
    val untouched = real && u.flag()
    val gainDb = if (real) u.d() else 0.0
    val latencySec = if (real) u.d() else 0.0
    val gaps = if (real) u.l() else 0
    val fileRate = if (real) u.i() else 0
    val bits = if (real) u.i() else 0
    val channels = if (real) u.i() else 0
    val codec = if (real) u.s() else ""
    val bitRate = if (real) u.l() else 0
    val bufferFrames = if (real) u.i() else 0
    val lowLatency = real && u.flag()
    val exclusive = real && u.flag()
    val at = SystemClock.elapsedRealtime()
    val sounding get() = play == Play.Playing || play == Play.Loading
}

data class Setting(val id: String, val page: String, val title: String, val help: String, val kind: Int, val standard: String, val value: String,
                   val choices: List<String>, val least: Double, val most: Double, val step: Double, val unit: String)
/** How many files are left out, and why. */
data class Left(val short: Int, val other: Int, val stems: Int)
/** One of them. Why: 1 too short, 2 not music, 3 a part of a song, 4 the whole song that lies with its parts. */
class LeftFile(val uri: String, val name: String, val path: String, val size: Long, val why: Int)
class ScanResult(u: Unpack) {
    val songs = u.i(); val added = u.i(); val changed = u.i(); val gone = u.i(); val closed = u.i()
    private val n = u.i()
    val canceled = u.flag()
    /** Taken out of the lists by this scan; and everything left out as things are now. */
    val out = u.i(); val left = Left(u.i(), u.i(), u.i())
    val problems = List(n) { u.s() to u.s() }
}
class LyricsText(val synced: Boolean, val lines: List<Pair<Long, String>>)

/** The one running player, as the screens and the background service see it. */
object Core {
    val scope = CoroutineScope(SupervisorJob() + Dispatchers.Main.immediate)
    private lateinit var app: Context
    var ready by mutableStateOf(false); private set
    var broken by mutableStateOf<String?>(null); private set
    var now by mutableStateOf(Now()); private set
    var song by mutableStateOf<Song?>(null); private set
    var shape by mutableStateOf<FloatArray?>(null); private set
    /** Goes up when any list may look different. */
    var lists by mutableIntStateOf(0); private set
    var sound by mutableIntStateOf(0); private set
    var message by mutableStateOf<String?>(null)
    var scanning by mutableStateOf<String?>(null); private set
    val watchers = mutableListOf<() -> Unit>() // the service; main thread only

    private val covers = object : LruCache<String, Bitmap>(48 shl 20) { override fun sizeOf(key: String, value: Bitmap) = value.byteCount }
    private val noCover = HashSet<String>()

    fun start(context: Context) {
        if (::app.isInitialized) return
        app = context.applicationContext
        scope.launch {
            try {
                withContext(Dispatchers.IO) {
                    Native.load(app)
                    Native.listener = { kind, text -> scope.launch { heard(kind, text) } }
                    Native.ask(Do.Open, Pack().s(app.getDatabasePath("hem.db").also { it.parentFile?.mkdirs() }.path))
                    // Other apps, a separate equalizer above all, find our sound by this number.
                    Native.ask(Do.Session, Pack().i(app.getSystemService(android.media.AudioManager::class.java).generateAudioSessionId()))
                }
                // Read straight from the app. A build without the list simply has no such page.
                phones = io { try { app.assets.open("headphones.bin").use { Native.ask(Do.PhonesLoad, Pack().b(it.readBytes())).i() } } catch (_: java.io.IOException) { null } }
                io { settings() }.forEach { opts[it.id] = it.value }
                readScan()
                ready = true
                watchDevices()
                refresh()
                if (roots().isNotEmpty()) scan(false)
            } catch (e: PlayerProblem) { broken = e.message } catch (e: UnsatisfiedLinkError) { broken = e.message }
        }
    }

    private fun heard(kind: Int, text: String) {
        when (kind) {
            0, 1 -> refresh()
            2 -> { lists++; refresh() }
            3 -> sound++
            4 -> { message = text; refresh() }
        }
    }

    /** Main thread. Cheap: a few numbers from the engine. */
    fun refresh() {
        if (!ready) return
        val n = Now(Native.ask(Do.Now), true)
        val other = n.song != now.song
        now = n
        if (other) shape = null
        if (other || song == null || song?.id != n.song) scope.launch {
            val s = if (n.song == 0L) null else io { songs(listOf(n.song)).firstOrNull() }
            if (now.song != n.song) return@launch
            song = s
            tell()
            if (s != null && shape == null) {
                val v = io { Native.ask(Do.Shape, Pack().l(s.id)).floats() }
                if (now.song == s.id) shape = v.takeIf { it.isNotEmpty() }
            }
        }
        tell()
        if (n.sounding) PlayerService.wake(app)
        Dac.pausedOrNot(n.sounding)
    }
    private fun tell() = watchers.toList().forEach { it() }

    suspend fun <T> io(f: () -> T): T = withContext(Dispatchers.IO) { f() }
    /** Runs something that may fail and says why when it does. */
    fun go(f: suspend () -> Unit) = scope.launch { guarded(f) }
    /** The same inside a screen: when the screen asks for something newer, the older answer is thrown away. */
    suspend fun guarded(f: suspend () -> Unit) { try { f() } catch (e: PlayerProblem) { message = e.message } }

    /** While a screen is open: only the numbers that move. */
    fun tick() { if (ready) now = Now(Native.ask(Do.Now), true) }

    // ---- playing. These return at once and are carried out in the order they were asked.
    private val inOrder = Dispatchers.IO.limitedParallelism(1)
    /** After everything asked before it, such as a setting changed a moment ago. */
    suspend fun <T> afterAll(f: () -> T): T = withContext(inOrder) { f() }
    /** Runs at once, or as soon as the player is open: a widget button may be what starts the app. */
    fun whenReady(f: suspend () -> Unit) = go { snapshotFlow { ready || broken != null }.first { it }; if (ready) f() }
    private fun tell(what: Do, p: Pack) { whenReady { withContext(inOrder) { Native.ask(what, p) }; refresh() } }
    private fun transport(n: Int) = tell(Do.Transport, Pack().i(n))
    /** The listener opened the app, not just came back to it. */
    fun opened() = whenReady { if (on("phone.open") && !now.sounding && now.song != 0L) play() }
    fun playPause() = transport(0)
    fun play() = transport(1)
    fun pause() = transport(2)
    fun stop() = transport(3)
    fun next() = transport(4)
    fun previous() = transport(5)
    fun nextList() = transport(6)
    fun previousList() = transport(7)
    fun seek(ms: Long) = tell(Do.Seek, Pack().l(ms))
    fun skip(ms: Long) = tell(Do.Skip, Pack().l(ms))
    /** Goes up when a file was opened from another app, so that the player comes to the front. */
    var opened by mutableIntStateOf(0); private set
    fun openFile(uri: String, name: String) = whenReady { withContext(inOrder) { Native.ask(Do.OpenFile, Pack().s(uri).s(name)) }; opened++; refresh() }
    fun playList(l: ListRef, song: Long = 0) = playText(l.text(), song)
    fun playText(list: String, song: Long) = go { if (!withContext(inOrder) { Native.ask(Do.PlayList, Pack().s(list).l(song)).flag() }) message = "This list has no songs in it"; refresh() }
    /** "Play ..." by voice: the first list whose name fits, or else the songs that do, or else anything. */
    fun playWords(q: String) {
        whenReady {
            playList(io {
                if (q.isBlank()) ListRef()
                else listOf(Kind.Playlist, Kind.Artist, Kind.Album, Kind.Genre).firstNotNullOfOrNull { k -> groups(k, q).firstOrNull()?.let { ListRef(k, it.key) } } ?: ListRef(search = q)
            })
        }
    }
    fun playQueue(place: Int) = tell(Do.PlayQueue, Pack().i(place))
    fun repeat(m: RepeatMode) = tell(Do.Repeat, Pack().i(m.ordinal))
    /** One of the extra buttons on the lock screen, by its place in the setting's list. */
    fun extra(n: Int) {
        val s = song
        when (n) {
            2 -> if (s != null) like(s.id, if (s.liked == 1) 0 else 1)
            3 -> if (s != null) like(s.id, if (s.liked == -1) 0 else -1)
            4 -> repeat(when (now.repeat) { RepeatMode.List -> RepeatMode.Song; RepeatMode.Song -> RepeatMode.Advance; else -> RepeatMode.List })
            5 -> shuffle(if (now.shuffle == ShuffleMode.Off) ShuffleMode.Songs else ShuffleMode.Off)
            6 -> skip(-10_000)
            7 -> skip(10_000)
            8 -> previousList()
            9 -> nextList()
        }
    }
    fun shuffle(m: ShuffleMode) = tell(Do.Shuffle, Pack().i(m.ordinal))
    fun sleep(seconds: Int, finishSong: Boolean) = tell(Do.Sleep, Pack().i(seconds).i(finishSong))
    fun enqueue(ids: List<Long>, next: Boolean) = go {
        withContext(inOrder) { Native.ask(Do.Enqueue, Pack().ls(ids).i(next)) }
        message = "${songs(ids.size)} added to the queue"
    }
    fun duck(level: Float) = tell(Do.Duck, Pack().d(level.toDouble()))
    fun save() = go { io { Native.ask(Do.Save) } }

    // ---- closing for real
    private var files = 0 // jobs that are changing files right now; main thread only
    /** Around everything that writes to the listener's files: closing waits for it, so no file is ever left half done. */
    suspend fun <T> writing(f: suspend () -> T): T { files++; try { return f() } finally { files-- } }
    var closing by mutableStateOf(false); private set
    /** Ends everything: the sound, the screens, the notification and the app itself. The place in the song is kept. */
    fun quit(c: Context) {
        if (closing) return
        closing = true
        val a = c.applicationContext
        scope.launch {
            try {
                if (ready) {
                    pause(); sleep(0, false)
                    if (files > 0) message = "Closing as soon as your files are written"
                    while (files > 0) delay(100)
                    afterAll { }
                    withTimeoutOrNull(3000) { while (Native.ask(Do.Now).let { Now(it, true) }.sounding) delay(50) } // it fades out first
                    delay(250) // what is already on its way to the speaker
                    withTimeoutOrNull(5000) { io { Native.ask(Do.ScanStop); Native.ask(Do.Save) } }
                }
            } catch (e: PlayerProblem) { android.util.Log.w("HEM", "closing", e) }
            PlayerService.end()
            a.getSystemService(android.app.ActivityManager::class.java).appTasks.forEach { it.finishAndRemoveTask() }
            delay(500) // the screens and the service say goodbye
            android.os.Process.killProcess(android.os.Process.myPid())
        }
    }

    // ---- lists. Call from a background thread (io).
    fun ids(l: ListRef): LongArray = Native.ask(Do.Ids, Pack().s(l.text())).longs()
    fun songs(ids: List<Long>): List<Song> = Native.ask(Do.Songs, Pack().ls(ids)).list {
        Song(l(), s(), s(), s(), s(), s(), s(), i(), i(), i(), l(), s(), i(), i(), i(), i(), i(), i(), l(), l(), l(), s(), s(), s(), s(), s(), flag())
    }
    private fun Unpack.group() = Group(s(), s(), s(), i(), i(), l(), i(), l())
    fun groups(k: Kind, search: String = "", sort: Int = 0, down: Boolean = false): List<Group> = Native.ask(Do.Groups, Pack().i(k.ordinal).s(search).i(sort).i(down)).list { group() }
    fun foldersIn(uri: String): List<Group> = Native.ask(Do.Folders, Pack().s(uri)).list { group() }
    fun albumsOf(k: Kind, key: String): List<Group> = Native.ask(Do.AlbumsOf, Pack().i(k.ordinal).s(key)).list { group() }
    fun counts(): List<Int> = Native.ask(Do.Counts).list { i() }
    fun items(playlist: Long): LongArray = Native.ask(Do.Items, Pack().l(playlist)).longs()
    fun lyrics(id: Long): LyricsText = Native.ask(Do.Lyrics, Pack().l(id)).let { u -> LyricsText(u.flag(), u.list { l() to s() }) }

    /** Something that changes the library, then redraws the lists. */
    fun change(what: Do, p: Pack, done: String? = null) = go {
        io { Native.ask(what, p) }
        lists++
        song?.let { s -> val fresh = io { songs(listOf(s.id)).firstOrNull() }; if (song?.id == s.id) song = fresh } // not when the next song has begun meanwhile
        tell()
        if (done != null) message = done
    }
    fun changed() { lists++ }
    fun like(id: Long, value: Int) = change(Do.Like, Pack().l(id).i(value))

    // ---- finding music
    fun roots(): List<String> = Native.ask(Do.Roots).list { s() }
    fun setRoots(v: List<String>) = go { io { Native.ask(Do.SetRoots, Pack().i(v.size).also { p -> v.forEach(p::s) }) }; lists++; scan(false) }
    private var job: Job? = null
    /** What the last whole scan went by, and how many it left out: too short, not music, stems. Empty before the first. */
    private var scannedWith by mutableStateOf(emptyList<String>())
    var leftOut by mutableStateOf<Left?>(null); private set
    private suspend fun readScan() {
        val (w, l) = io { get("scan.with").split('|') to get("scan.left").split('|') }
        scannedWith = w; leftOut = l.map { it.toIntOrNull() ?: 0 }.let { if (it.size == 3) Left(it[0], it[1], it[2]) else null }
    }
    /** This setting was changed after the last scan, so the lists do not follow it yet. */
    fun scanDue(id: String): Boolean = scannedWith.size == 3 && when (id) { "lib.shortest" -> scannedWith[0] != opt(id); "lib.music" -> scannedWith[1] != opt(id); "lib.stems" -> scannedWith[2] != opt(id); else -> false }
    fun leftOutWords(l: Left) = listOfNotNull(if (l.short > 0) "${l.short} shorter than ${clock(num("lib.shortest") * 1000L)}" else null, if (l.other > 0) "${l.other} not music" else null, if (l.stems > 0) "${l.stems} stems" else null).joinToString(", ")
    /** `tell`: the listener asked for it, so say how it went even when nothing is new. */
    fun scan(everything: Boolean, quiet: Boolean = false, tell: Boolean = false) {
        if (job?.isActive == true) return
        job = go {
            val watch = scope.launch {
                while (true) {
                    val u = Native.ask(Do.ScanNow)
                    val found = u.i(); val read = u.i()
                    scanning = if (read > 0) "Reading songs: $read of $found" else "Looking for music"
                    delay(300)
                }
            }
            try {
                afterAll { } // a setting changed a moment ago counts already
                val before = leftOut
                val r = io { ScanResult(Native.ask(Do.Scan, Pack().i(everything))) }
                readScan()
                val left = if (r.canceled) "" else leftOutWords(r.left)
                val news = !r.canceled && (r.out > 0 || (before ?: Left(0, 0, 0)) != r.left)
                if (r.canceled) { if (tell) message = "Stopped. What was read so far is kept." }
                else if (((r.added + r.gone > 0 || everything || tell) && !quiet) || news) message = "${songs(r.songs)}, ${r.added} new" + (if (r.gone > 0) ", ${r.gone} gone" else "") + (if (r.problems.isNotEmpty()) ", ${r.problems.size} could not be read" else "") + (if (left.isNotEmpty()) ". Left out: $left" else if (tell || news) ". Nothing left out" else "")
                if (r.closed > 0) message = "A music folder could not be opened. Its songs were kept in the list."
            } finally { watch.cancel(); scanning = null }
        }
    }
    fun leftFiles(): List<LeftFile> = Native.ask(Do.LeftOut).list { LeftFile(s(), s(), s(), l(), i()) }
    /** After some of them were deleted: count again. */
    fun leftChanged() = go { val v = io { leftFiles() }; val n = Left(v.count { it.why == 1 }, v.count { it.why == 2 }, v.count { it.why > 2 }); io { set("scan.left", "${n.short}|${n.other}|${n.stems}") }; leftOut = n }
    fun stopScan() = go { io { Native.ask(Do.ScanStop) } }

    // ---- settings
    /** All of them, or with a kind of output (as in kindNames) what that kind can have for itself. */
    fun settings(output: Int = -1): List<Setting> = Native.ask(Do.Options, Pack().i(output)).list { Setting(s(), s(), s(), s(), i(), s(), s(), list { s() }, d(), d(), d(), s()) }
    /** How many headphone models the app knows, or null when this build came without the list. */
    var phones by mutableStateOf<Int?>(null); private set
    class Phone(val index: Int, val name: String, val source: String, val rig: String)
    fun phones(what: Do, words: String) = Native.ask(what, Pack().s(words)).list { Phone(i(), s(), s(), s()) }

    private val opts = mutableStateMapOf<String, String>()
    /** A setting's value right now. Screens that read it redraw when it changes. */
    fun opt(id: String): String = opts[id] ?: ""
    fun on(id: String) = opt(id) == "1"
    fun num(id: String) = opt(id).toDoubleOrNull()?.toInt() ?: 0
    /** After a backup came back. */
    fun reread() = go { io { settings() }.forEach { opts[it.id] = it.value }; newCovers(); lists++; refresh(); scan(false) }
    fun setSetting(id: String, value: String) = go {
        opts[id] = withContext(inOrder) { Native.ask(Do.SetOption, Pack().s(id).s(value)); Native.ask(Do.Option, Pack().s(id)).s() }
        tell()
    }

    // ---- where the sound goes
    class Device(val id: String, val name: String, val kind: Int)
    var device by mutableStateOf(Device("", "", 5)); private set
    val kindNames = listOf("wired headphones", "the phone's speaker", "Bluetooth", "USB", "casting", "other outputs")
    private fun kind(d: AudioDeviceInfo) = when (d.type) {
        AudioDeviceInfo.TYPE_WIRED_HEADPHONES, AudioDeviceInfo.TYPE_WIRED_HEADSET, AudioDeviceInfo.TYPE_LINE_ANALOG -> 0
        AudioDeviceInfo.TYPE_BUILTIN_SPEAKER -> 1
        AudioDeviceInfo.TYPE_BLUETOOTH_A2DP, 26, 27, 30 -> 2 // the last three: Bluetooth LE headset, speaker, broadcast
        AudioDeviceInfo.TYPE_USB_DEVICE, AudioDeviceInfo.TYPE_USB_HEADSET, AudioDeviceInfo.TYPE_USB_ACCESSORY -> 3
        else -> 5
    }
    private var lookAgain: () -> Unit = {}
    /** Our USB driver took the DAC, or gave it back. The phone needs a moment to notice. */
    fun dacChanged() {
        tell()
        if (Dac.now == null) scope.launch { delay(4500); lookAgain() }
    }
    /** When Bluetooth sound last connected. */
    var bluetoothAt = -60_000L; private set
    private fun watchDevices() {
        val audio = app.getSystemService(AudioManager::class.java)
        fun look() {
            val all = if (Build.VERSION.SDK_INT >= 33) audio.getAudioDevicesForAttributes(AudioAttributes.Builder().setUsage(AudioAttributes.USAGE_MEDIA).build())
                else audio.getDevices(AudioManager.GET_DEVICES_OUTPUTS).toList()
            // Older phones only list what is there; music goes to the first of these that is.
            val d = listOf(2, 3, 0, 1, 5).firstNotNullOfOrNull { k -> all.firstOrNull { kind(it) == k } } ?: return
            val name = if (kind(d) == 1) "Phone speaker" else d.productName?.toString()?.ifEmpty { null } ?: kindNames[kind(d)]
            val new = Device("${kind(d)} $name", name, kind(d))
            if (new.id == device.id) return
            if (Dac.ours() && device.kind == 3) return // we hold it, or it is just coming back
            device = new
            tell(Do.Device, Pack().s(new.id).i(new.kind))
        }
        var first = true // the phone starts by telling what was there all along
        audio.registerAudioDeviceCallback(object : AudioDeviceCallback() {
            override fun onAudioDevicesAdded(added: Array<out AudioDeviceInfo>) {
                look()
                val was = first
                if (!was && added.any { it.isSink && kind(it) == 2 }) bluetoothAt = SystemClock.elapsedRealtime()
                first = false
                if (!was && now.sounding && !Dac.ours() && on("phone.usb") && added.any { it.isSink && kind(it) == 3 }) return pause()
                if (was || now.sounding || song == null || Dac.ours()) return
                if (added.any { it.isSink && (kind(it) == 0 || kind(it) == 3) } && on("phone.plug") || added.any { it.isSink && kind(it) == 2 } && on("phone.bt")) scope.launch {
                    val to = device.id
                    delay(num("phone.wait") * 1000L)
                    if (!now.sounding && device.id == to) play() // not when they came off again meanwhile
                }
            }
            override fun onAudioDevicesRemoved(removed: Array<out AudioDeviceInfo>) = look()
        }, null)
        lookAgain = ::look
        look()
    }
    fun get(name: String): String = Native.ask(Do.Get, Pack().s(name)).s()
    fun set(name: String, value: String) = go { io { Native.ask(Do.Set, Pack().s(name).s(value)) } }

    /** After a cover changed. */
    fun newCovers() { covers.evictAll(); synchronized(noCover) { noCover.clear() } }

    // ---- pictures
    /** Background thread. The picture of a song, no bigger than needed, or null. */
    fun cover(id: String, small: Boolean): Bitmap? {
        val key = if (small) "s$id" else "b$id"
        covers.get(key)?.let { return it }
        if (synchronized(noCover) { id in noCover }) return null
        val b = try { Native.ask(Do.Cover, Pack().l(id.toLong())).raw() } catch (_: PlayerProblem) { return null }
        val o = BitmapFactory.Options().apply { inJustDecodeBounds = true }
        BitmapFactory.decodeByteArray(b, 0, b.size, o)
        if (o.outWidth <= 0) { synchronized(noCover) { noCover += id }; return null }
        val most = if (small) 192 else 1440
        var n = 1
        while (max(o.outWidth, o.outHeight) / (n * 2) >= most) n *= 2
        o.inJustDecodeBounds = false
        o.inSampleSize = n
        return BitmapFactory.decodeByteArray(b, 0, b.size, o)?.also { covers.put(key, it) }
    }

    fun songs(n: Int) = if (n == 1) "1 song" else "$n songs"
    fun open(context: Context) = Intent(context, MainActivity::class.java).addFlags(Intent.FLAG_ACTIVITY_SINGLE_TOP or Intent.FLAG_ACTIVITY_CLEAR_TOP)
}
