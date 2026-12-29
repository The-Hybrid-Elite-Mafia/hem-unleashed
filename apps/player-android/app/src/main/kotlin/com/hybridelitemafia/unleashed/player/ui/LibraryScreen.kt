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
    fun pickedMenu() {}
    fun options() {}
}

@Composable
fun LibraryScreen(l: LibraryState, act: LibraryActions, p: PlayerState, player: PlayerActions, onOpenPlayer: () -> Unit, state: LazyListState = rememberLazyListState()) {
    val s = LocalSkin.current
    Plate(Tab.Library, player::tab, { MiniPlayer(p, player, onOpenPlayer) }) {
        if (l.groups.isEmpty()) TitleRow(l.title, l.detail, if (l.back) act::back else null) { RoundKey(Icons.more, "Folders and list options", act::options) }
        else l.groups.chunked(if (LocalWide.current) 8 else 4).forEachIndexed { r, row ->
            val wide = LocalWide.current
            Row(horizontalArrangement = Arrangement.spacedBy(if (wide) 2.u else 8.u)) {
                row.forEachIndexed { c, name -> Push(name, { act.group(r * 4 + c) }, Modifier.weight(1f), if (r * 4 + c == l.group) Look.Chosen else Look.Plain, size = 13) }
                if (!wide) repeat(4 - row.size) { Spacer(Modifier.weight(1f)) }
            }
        }
        Row(Modifier.fillMaxWidth().padding(end = 8.u), Arrangement.spacedBy(8.u), Alignment.CenterVertically) {
            if (l.count > 0) {
                if (l.picking) Push("With ${l.picked.size} picked", act::pickedMenu, Modifier.weight(2f), if (l.picked.isEmpty()) Look.Plain else Look.Filled)
                else {
                    Push("Shuffle", act::shuffleAll, Modifier.weight(1f), Look.Filled)
                    Push("Play", act::playAll, Modifier.weight(1f))
                }
                Push(if (l.picking) "Done" else "Select", act::select, Modifier.weight(1f), if (l.picking) Look.Chosen else Look.Plain)
            } else if (l.groups.isNotEmpty()) Box(Modifier.weight(1f).padding(end = 16.u), Alignment.CenterEnd) { Txt("List options", body(14, s.soft, FontWeight.Medium)) }
            if (l.groups.isNotEmpty()) RoundKey(Icons.more, "Folders and list options", act::options)
        }
        l.note?.let { Txt(it, body(13, s.warm), Modifier.fillMaxWidth().padding(horizontal = 24.u, vertical = 4.dp)) }
        Glass(Modifier.fillMaxWidth().weight(1f).padding(top = 14.u)) {
            LazyColumn(Modifier.fillMaxSize(), state) {
                items(l.lines, key = { "g" + it.key }) { GroupRowLine(it, act) }
                items(l.count) { i ->
                    val row = l.row(i)
                    if (row == null) Spacer(Modifier.fillMaxWidth().height(Pic[LocalLine.current] + Gap[LocalLine.current] * 2 + 1.dp))
                    else SongLine(row, row.id == l.playingId, if (l.picking) i in l.picked else null, { if (l.picking) act.pick(i) else act.play(i, row) }, { act.rowMenu(i, row) })
                }
                if (l.count == 0 && l.lines.isEmpty() && l.empty.isNotEmpty()) item { BasicTextBlock(l.empty, Modifier.padding(16.dp)) }
            }
        }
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
