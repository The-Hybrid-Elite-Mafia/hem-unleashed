// HEM Unleashed. Copyright (C) 2026 Hybrid Elite Mafia. GPL-3.0-or-later.
package com.hybridelitemafia.unleashed.player

import androidx.compose.foundation.layout.*
import androidx.compose.foundation.lazy.*
import androidx.compose.runtime.*
import androidx.compose.ui.*
import androidx.compose.ui.unit.dp
import com.hybridelitemafia.unleashed.player.ui.*
import java.text.DateFormat
import java.util.Date

/** Which lists have a button at the top of the library. */
@Composable
fun ListsPlace(x: Screens, open: () -> Unit) = Page("Buttons in the library", { x.back() }, Tab.Library, playerState(), x.player, open) {
    val on = x.chips
    LazyColumn(Modifier.weight(1f)) {
        items(AllLists) { k ->
            fun turn() { val v = if (k in on) on - k else on + k; if (v.isEmpty()) Core.message = "Leave at least one" else x.chips(v) }
            MenuRow(k.title, trailing = { Toggle(k in on, k.title, { turn() }) }) { turn() }
        }
    }
}

private class Mark(val id: Long, val song: Long, val at: Long, val made: Long, val note: String)

/** Places the listener marked in songs. */
@Composable
fun MarksPlace(x: Screens, open: () -> Unit) = Page("Bookmarks", { x.back() }, Tab.Library, playerState(), x.player, open) {
    var all by remember { mutableStateOf<List<Pair<Mark, Song?>>?>(null) }
    LaunchedEffect(Core.lists) {
        all = Core.io {
            val m = Native.ask(Do.Bookmarks).list { Mark(l(), l(), l(), l(), s()) }.sortedByDescending { it.made }
            val songs = Core.songs(m.map { it.song }.distinct()).associateBy { it.id }
            m.map { it to songs[it.song] }
        }
    }
    fun play(m: Mark) = Core.go { Core.playList(ListRef(Kind.Bookmarks), m.song).join(); Core.seek(m.at) }
    val v = all
    LazyColumn(Modifier.weight(1f)) {
        items(v ?: emptyList(), key = { it.first.id }) { (m, song) ->
            val name = song?.title ?: "A song that is gone"
            val place = "At ${clock(m.at)}, made ${DateFormat.getDateInstance().format(Date(m.made * 1000))}"
            MenuRow(m.note.ifEmpty { name }, if (m.note.isEmpty()) place else "$name. $place", trailing = {
                IconButton(Icons.more, "Menu for the bookmark in $name", LocalSkin.current.soft, {
                    x.menu(name, place, if (song != null) Choice("Play from here") { play(m) } else null,
                        Choice("Write a note", m.note) { x.ask("Note", m.note) { t -> Core.change(Do.Bookmark, Pack().l(m.song).l(m.at).s(t).l(m.made)); Core.change(Do.DropBookmark, Pack().l(m.id)) } },
                        Choice("Remove this bookmark", alarm = true) { Core.change(Do.DropBookmark, Pack().l(m.id)) })
                }, size = 18.dp)
            }) { if (song != null) play(m) }
        }
        if (v?.isEmpty() == true) item { BasicTextBlock("No bookmarks yet. Make one from the menu on the player.", Modifier.padding(16.dp)) }
    }
}

/** One file with everything the listener made. The numbers are the parts in library.h. */
@Composable
fun BackupPlace(x: Screens, open: () -> Unit) = Page("Backup", { x.back() }, Tab.Menu, playerState(), x.player, open) {
    var parts by remember { mutableIntStateOf(127) }
    LazyColumn(Modifier.weight(1f)) {
        items(listOf(1 to "Settings, equalizer and presets", 2 to "Likes, stars and play counts", 4 to "Playlists", 8 to "The queue", 16 to "Internet stations", 32 to "Bookmarks", 64 to "Music folders")) { (n, name) ->
            MenuRow(name, trailing = { Toggle(parts and n != 0, name, { parts = parts xor n }) }) { parts = parts xor n }
        }
        item { Column(Modifier.fillMaxWidth().padding(16.dp), Arrangement.spacedBy(10.dp)) {
            fun some(f: () -> Unit) { if (parts == 0) Core.message = "Turn on at least one part" else f() }
            Push("Save a backup", { some { x.host.backup(parts) } }, Modifier.fillMaxWidth(), Look.Filled)
            Push("Bring a backup back", { some { x.menu("Bring a backup back?", "The parts turned on above are replaced by what is in the file. Your songs are not touched", Choice("Choose the file") { x.forgetKept(); x.host.restore(parts) }, Choice("Never mind") {}) } }, Modifier.fillMaxWidth())
        } }
    }
}

/** What the buttons under the play button can be. */
val PlayerKeys = linkedMapOf("sleep" to "Sleep", "repeat" to "Repeat", "shuffle" to "Shuffle", "lyrics" to "Lyrics", "queue" to "Queue", "playlist" to "Add to a playlist",
    "mark" to "Bookmark this place", "speed" to "Speed", "back" to "Back 10 seconds", "forward" to "Forward 10 seconds", "details" to "Song details", "share" to "Share", "check" to "Check the sound", "volume" to "Volume")

fun Screens.speedMenu() = menu("Speed", "The pitch stays the same", *listOf(50, 75, 90, 100, 110, 125, 150, 175, 200).map { v -> Choice(if (v == 100) "Normal" else "%.2f times".format(v / 100f), on = v == Core.num("play.tempo")) { Core.setSetting("play.tempo", "$v") } }.toTypedArray())

fun Screens.playerKeys(): List<PlayerKey> {
    val p = playerState(); val s = Core.song; val tempo = Core.num("play.tempo")
    return keys.map { k -> when (k) {
        "sleep" -> PlayerKey(p.sleep ?: "Sleep", p.sleep != null) { player.sleep() }
        "repeat" -> PlayerKey(p.repeat, p.repeatOn) { player.repeat() }
        "shuffle" -> PlayerKey(p.shuffle, p.shuffleOn) { player.shuffle() }
        "lyrics" -> PlayerKey("Lyrics") { player.lyrics() }
        "queue" -> PlayerKey("Queue", Core.now.queue) { go(Place.Library(Kind.Queue)) }
        "playlist" -> PlayerKey("Add to") { if (s != null) addTo(listOf(s.id)) }
        "mark" -> PlayerKey("Bookmark") { if (s != null) Core.change(Do.Bookmark, Pack().l(s.id).l(Core.now.positionMs).s("").l(System.currentTimeMillis() / 1000), "Bookmark made") }
        "speed" -> PlayerKey(if (tempo == 100) "Speed" else "%.2f x".format(tempo / 100f), tempo != 100) { speedMenu() }
        "back" -> PlayerKey("- 10 s") { Core.skip(-10_000) }
        "forward" -> PlayerKey("+ 10 s") { Core.skip(10_000) }
        "details" -> PlayerKey("Details") { if (s != null && !s.stream) go(Place.Tags(listOf(s))) }
        "volume" -> PlayerKey("Volume") { volume() }
        "share" -> PlayerKey("Share") { if (s != null) host.share(listOf(s)) }
        else -> PlayerKey("Check") { if (s != null && !s.stream) go(Place.Check(s)) }
    } }
}

/** Up to four of them, in the order they were turned on. */
@Composable
fun KeysPlace(x: Screens, open: () -> Unit) = Page("Buttons on the player", { x.back() }, Tab.Menu, playerState(), x.player, open) {
    val on = x.keys
    LazyColumn(Modifier.weight(1f)) {
        items(PlayerKeys.entries.toList(), key = { it.key }) { (k, name) ->
            fun turn() { if (k in on) { if (on.size > 1) x.keys(on - k) else Core.message = "Leave at least one" } else if (on.size < 4) x.keys(on + k) else Core.message = "Four fit. Turn one off first" }
            MenuRow(name, if (k in on) "Button ${on.indexOf(k) + 1}" else "", trailing = { Toggle(k in on, name, { turn() }) }) { turn() }
        }
    }
}

/** Every file that is left out of the lists, by reason. Here they can be looked through, and deleted together. */
@Composable
fun LeftOutPlace(x: Screens, open: () -> Unit) = Page("Left out", { x.back() }, Tab.Library, playerState(), x.player, open) {
    val s = LocalSkin.current
    var all by remember { mutableStateOf<List<LeftFile>?>(null) }
    var kind by remember { mutableIntStateOf(0) }
    var picked by remember { mutableStateOf(emptySet<String>()) }
    LaunchedEffect(Core.lists, Core.scanning == null) { val v = Core.io { Core.leftFiles() }; all = v; val there = v.mapTo(HashSet()) { it.uri }; picked = picked.filterTo(HashSet()) { it in there } }
    val v = all ?: return@Page
    val kinds = listOf("Stems" to v.filter { it.why > 2 }, "Not music" to v.filter { it.why == 2 }, "Too short" to v.filter { it.why == 1 })
    val shown = kinds[kind].second
    Row(Modifier.fillMaxWidth().padding(vertical = 6.dp), Arrangement.spacedBy(4.dp)) {
        kinds.forEachIndexed { i, (name, l) -> Push("$name ${l.size}", { kind = i; picked = emptySet() }, Modifier.weight(1f), if (i == kind) Look.Chosen else Look.Plain, size = 12) }
    }
    LazyColumn(Modifier.weight(1f)) {
        items(shown, key = { it.uri }) { f ->
            val on = f.uri in picked
            fun turn() { picked = if (on) picked - f.uri else picked + f.uri }
            MenuRow(f.name, (if (f.why == 4) "The whole song, beside its stems. " else "") + "${f.path}, %.1f MB".format(f.size / 1048576.0), { Toggle(on, "Pick ${f.name}", { turn() }) }) { turn() }
        }
        if (shown.isEmpty()) item { BasicTextBlock("Nothing is left out here.", Modifier.padding(16.dp)) }
    }
    if (shown.isNotEmpty()) Row(Modifier.fillMaxWidth().padding(vertical = 6.dp), Arrangement.spacedBy(6.dp)) {
        Push(if (picked.size == shown.size) "Pick none" else "Pick all", { picked = if (picked.size == shown.size) emptySet() else shown.mapTo(HashSet()) { it.uri } }, Modifier.weight(1f))
        Push(if (picked.isEmpty()) "Delete" else "Delete ${picked.size}", {
            val out = shown.filter { it.uri in picked }
            if (out.isEmpty()) Core.message = "Pick some first" else {
                val whole = out.count { it.why == 4 }
                x.menu("Delete ${if (out.size == 1) out[0].name else "${out.size} files"} from the phone?", "The files are gone for good." + if (whole > 0) " $whole of them ${if (whole == 1) "is a whole song, not a stem" else "are whole songs, not stems"}." else "",
                    Choice("Keep") {}, Choice("Delete for good", alarm = true) { x.host.deleteFiles(out.mapIndexed { i, f -> f.song(-1L - i) }) })
            }
        }, Modifier.weight(1f), Look.Alarm)
    }
}
/** Enough of a song for the phone to be asked about its file. */
private fun LeftFile.song(id: Long) = Song(id, name, "", "", "", "", "", 0, 0, 0, 0, "", 0, 0, 0, 0, 0, 0, size, 0, 0, uri, name, "", "", "", false)
