// HEM Unleashed. Copyright (C) 2026 Hybrid Elite Mafia. GPL-3.0-or-later.
package com.hybridelitemafia.unleashed.player.ui

import androidx.compose.foundation.*
import androidx.compose.foundation.gestures.*
import androidx.compose.foundation.layout.*
import androidx.compose.foundation.lazy.*
import androidx.compose.foundation.shape.*
import androidx.compose.runtime.*
import androidx.compose.ui.*
import androidx.compose.ui.draw.*
import androidx.compose.ui.geometry.*
import androidx.compose.ui.graphics.*
import androidx.compose.ui.input.pointer.*
import androidx.compose.ui.semantics.*
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.unit.*

/** A line for an album, artist, folder, genre, playlist and so on. */
@Immutable
data class GroupLine(val key: String, val title: String, val detail: String, val art: String?, val folder: Boolean = false)

@Immutable
data class LibraryState(
    val title: String = "Library", val back: Boolean = false, val detail: String = "",
    val groups: List<String> = emptyList(), val group: Int = -1,
    val lines: List<GroupLine> = emptyList(),
    val count: Int = 0, val row: (Int) -> SongRow? = { null },
    val playingId: Long? = null, val picked: Set<Int> = emptySet(), val picking: Boolean = false,
    val empty: String = "", val note: String? = null,
    val covers: Boolean = false, val letters: Boolean = false, // groups as big covers; a strip with letters to jump to
)

interface LibraryActions {
    fun back() {}
    fun group(i: Int) {}
    fun open(line: GroupLine) {}
    fun lineMenu(line: GroupLine) {}
    fun play(at: Int, row: SongRow) {}
    fun rowMenu(at: Int, row: SongRow) {}
    fun pick(at: Int) {}
    fun shuffleAll() {}
    fun playAll() {}
    fun select() {}
    fun pickAll() {}
    fun pickedMenu() {}
    fun options() {}
    /** The place in the list where a letter starts. */
    suspend fun letter(c: Char): Int = 0
}

@Composable
fun LibraryScreen(l: LibraryState, act: LibraryActions, p: PlayerState, player: PlayerActions, onOpenPlayer: () -> Unit, state: LazyListState = rememberLazyListState()) {
    val s = LocalSkin.current
    Plate(Tab.Library, player::tab, { MiniPlayer(p, player, onOpenPlayer) }) {
        if (l.groups.isEmpty()) TitleRow(l.title, l.detail, if (l.back) act::back else null) { RoundKey(Icons.more, "Folders and list options", act::options) }
        else l.groups.chunked(if (LocalWide.current) 8 else 4).forEachIndexed { r, row ->
            val wide = LocalWide.current; val n = if (wide) 8 else 4
            Row(horizontalArrangement = Arrangement.spacedBy(if (wide) 2.u else 8.u)) {
                row.forEachIndexed { c, name -> Push(name, { act.group(r * n + c) }, Modifier.weight(1f), if (r * n + c == l.group) Look.Chosen else Look.Plain, size = 13) }
                if (!wide) if (l.groups.size > n) repeat(n - row.size) { Spacer(Modifier.weight(1f)) }
            }
        }
        Row(Modifier.fillMaxWidth().padding(end = 8.u), Arrangement.spacedBy(8.u), Alignment.CenterVertically) {
            if (l.count > 0) {
                if (l.picking) {
                    Push(if (l.picked.isEmpty()) "Tap songs" else if (l.picked.size > 999) "${l.picked.size}" else "${l.picked.size} picked", act::pickedMenu, Modifier.weight(1.1f), if (l.picked.isEmpty()) Look.Plain else Look.Filled)
                    Push(if (l.picked.size == l.count) "Select none" else "Select all", act::pickAll, Modifier.weight(1.25f))
                }
                else {
                    Push("Shuffle", act::shuffleAll, Modifier.weight(1f), Look.Filled)
                    Push("Play", act::playAll, Modifier.weight(1f))
                }
                Push(if (l.picking) "Done" else "Select", act::select, Modifier.weight(if (l.picking) .8f else 1f), if (l.picking) Look.Chosen else Look.Plain)
            } else if (l.groups.isNotEmpty()) Box(Modifier.weight(1f).padding(end = 16.u), Alignment.CenterEnd) { Txt("List options", body(14, s.soft, FontWeight.Medium)) }
            if (l.groups.isNotEmpty()) RoundKey(Icons.more, "Folders and list options", act::options)
        }
        l.note?.let { Txt(it, body(13, s.warm), Modifier.fillMaxWidth().padding(horizontal = 24.u, vertical = 4.dp)) }
        Glass(Modifier.fillMaxWidth().weight(1f).padding(top = 14.u)) {
            val across = if (LocalWide.current) 5 else 3
            val strip = l.letters && l.count + l.lines.size > 24
            LazyColumn(Modifier.fillMaxSize().padding(end = if (strip) Strip else 0.dp), state) {
                if (l.covers) items(l.lines.chunked(across), key = { "c" + it[0].key }) { row ->
                    Row(Modifier.fillMaxWidth().padding(horizontal = 14.u, vertical = 10.u), Arrangement.spacedBy(14.u)) {
                        row.forEach { GroupTile(it, act, Modifier.weight(1f)) }
                        repeat(across - row.size) { Spacer(Modifier.weight(1f)) }
                    }
                } else items(l.lines, key = { "g" + it.key }) { GroupRowLine(it, act) }
                items(l.count) { i ->
                    val row = l.row(i)
                    if (row == null) Spacer(Modifier.fillMaxWidth().height(Pic[LocalLine.current] + Gap[LocalLine.current] * 2 + 1.dp))
                    else SongLine(row, row.id == l.playingId, if (l.picking) i in l.picked else null, { if (l.picking) act.pick(i) else act.play(i, row) }, { act.rowMenu(i, row) })
                }
                if (l.count == 0 && l.lines.isEmpty() && l.empty.isNotEmpty()) item { BasicTextBlock(l.empty, Modifier.padding(16.dp)) }
            }
            if (strip) Letters(act, state, if (l.covers && l.lines.isNotEmpty()) across else 1)
        }
    }
}

private val Strip = 24.dp

/** Slide a finger down the letters to run through a long list. */
@Composable
private fun BoxScope.Letters(act: LibraryActions, state: LazyListState, across: Int) {
    val s = LocalSkin.current
    var at by remember { mutableStateOf<Char?>(null) }
    val go by rememberUpdatedState(act)
    LaunchedEffect(at) { at?.let { state.scrollToItem(go.letter(it) / across) } }
    BoxWithConstraints(Modifier.align(Alignment.CenterEnd).fillMaxHeight().width(Strip + 4.dp).padding(vertical = 26.u)
        .semantics { contentDescription = "Jump to a letter" }
        .pointerInput(Unit) {
            awaitEachGesture {
                fun mark(y: Float) { at = Abc[(y / size.height * Abc.length).toInt().coerceIn(0, Abc.length - 1)] }
                val d = awaitFirstDown(); d.consume(); mark(d.position.y)
                while (true) { val e = awaitPointerEvent().changes.first(); e.consume(); if (!e.pressed) break; mark(e.position.y) }
                at = null
            }
        }, Alignment.CenterEnd) {
        // As many letters as fit; the ones between them can still be reached.
        val step = maxOf(1, kotlin.math.ceil(Abc.length * 13.dp.value / maxHeight.value).toInt())
        Column(Modifier.fillMaxHeight().width(Strip), Arrangement.SpaceEvenly, Alignment.CenterHorizontally) {
            for (c in Abc.filterIndexed { i, _ -> i % step == 0 }) Txt("$c", body(10, if (c == at) s.accent else s.soft, FontWeight.SemiBold))
        }
    }
    at?.let { Glass(Modifier.align(Alignment.Center).size(260.u), LocalArmor.current.rimScreen, 40) { Box(Modifier.fillMaxSize(), Alignment.Center) { Txt("$it", body(38, s.accent, FontWeight.Bold)) } } }
}
private const val Abc = "#ABCDEFGHIJKLMNOPQRSTUVWXYZ"

/** An album, artist or other group as a big cover with its name below. */
@Composable
private fun GroupTile(g: GroupLine, act: LibraryActions, modifier: Modifier) {
    val s = LocalSkin.current
    Column(modifier.combinedClickable(onLongClickLabel = "Menu for ${g.title}", onLongClick = { act.lineMenu(g) }) { act.open(g) }) {
        Cover(g.art, Modifier.fillMaxWidth().aspectRatio(1f), small = false)
        Txt(g.title, body(13, s.text, FontWeight.SemiBold), Modifier.padding(top = 3.dp))
        Txt(g.detail, body(11, s.soft))
    }
}

/** The name of a page, with the way back in front of it and one more button behind. */
@Composable
fun TitleRow(title: String, detail: String = "", back: (() -> Unit)?, end: @Composable () -> Unit = {}) {
    val s = LocalSkin.current
    Row(Modifier.fillMaxWidth().heightIn(min = 48.dp).padding(start = if (back != null) 4.u else 24.u, bottom = 16.u), verticalAlignment = Alignment.CenterVertically) {
        if (back != null) { RoundKey(Icons.back, "Back", back); Spacer(Modifier.width(18.u)) }
        Column(Modifier.weight(1f).padding(end = 10.u)) {
            Txt(title, body(17, s.text, FontWeight.Bold))
            if (detail.isNotEmpty()) Txt(detail, body(13, s.soft))
        }
        end()
    }
}

/** How tall the lines of a list are: 0 small, 1 normal, 2 large. */
val LocalLine = compositionLocalOf { 1 }
private val Pic = listOf(38.dp, 49.dp, 66.dp)
private val Gap = listOf(5.dp, 3.dp, 6.dp)

@Composable
fun BasicTextBlock(text: String, modifier: Modifier = Modifier) = Txt(text, body(15, LocalSkin.current.soft, line = 22.sp), modifier.fillMaxWidth(), lines = 40)

/** The thin line under a list line, across the whole glass. */
@Composable
fun Modifier.ruled(): Modifier { val c = LocalSkin.current.line; return drawBehind { drawLine(c, Offset(0f, size.height - .5.dp.toPx()), Offset(size.width, size.height - .5.dp.toPx()), 1.dp.toPx()) } }

@Composable
fun GroupRowLine(g: GroupLine, act: LibraryActions) {
    val s = LocalSkin.current
    val n = LocalLine.current
    Row(Modifier.fillMaxWidth().ruled().clickable { act.open(g) }.padding(start = 20.u, top = Gap[n], bottom = Gap[n] + 1.dp), verticalAlignment = Alignment.CenterVertically) {
        if (g.folder) Box(Modifier.size(Pic[n]), Alignment.Center) { Icon(Icons.folder, s.accent, 28.dp) } else Cover(g.art, Modifier.size(Pic[n]))
        Column(Modifier.weight(1f).padding(start = 12.dp, end = 4.dp)) {
            Txt(g.title, body(if (n == 0) 14 else 16, s.text, FontWeight.SemiBold))
            Txt(g.detail, body(13, s.soft))
        }
        IconButton(Icons.more, "Menu for ${g.title}", s.soft, { act.lineMenu(g) }, size = 18.dp)
    }
}

@Composable
fun SongLine(row: SongRow, playing: Boolean, picked: Boolean?, onTap: () -> Unit, onMenu: () -> Unit) {
    val s = LocalSkin.current
    val n = LocalLine.current
    Row(
        Modifier.fillMaxWidth().background(if (playing || picked == true) s.meter.copy(alpha = .5f) else Color.Transparent).ruled()
            .clickable(onClick = onTap).padding(start = 20.u, top = Gap[n], bottom = Gap[n] + 1.dp),
        verticalAlignment = Alignment.CenterVertically,
    ) {
        Cover(row.art, Modifier.size(Pic[n]))
        Column(Modifier.weight(1f).padding(start = 12.dp, end = 4.dp)) {
            Txt(row.title, body(if (n == 0) 14 else 16, if (playing) s.accent else s.text, FontWeight.SemiBold))
            Txt(listOf(if (row.rating > 0) "★".repeat(row.rating) else "", row.artist, row.type).filter { it.isNotEmpty() }.joinToString(", "), body(13, s.soft))
        }
        if (row.lengthMs > 0) Txt(clock(row.lengthMs), body(13, s.soft, FontWeight.Medium))
        if (picked != null) Pick(picked, Modifier.padding(horizontal = 6.dp)) else IconButton(Icons.more, "Menu for ${row.title}", s.soft, onMenu, size = 18.dp)
    }
}

/** A small round button that shows a choice: lit with a check when it is on. The line around it takes the tap. */
@Composable
fun Pick(on: Boolean, modifier: Modifier = Modifier) {
    val a = LocalArmor.current
    Box(modifier.size(96.u).drawBehind { whole(if (on) a.roundCyan else a.round, Rect(Offset.Zero, size)) }, Alignment.Center) { if (on) Icon(Icons.check, DarkSkin.text, 44.u) }
}
