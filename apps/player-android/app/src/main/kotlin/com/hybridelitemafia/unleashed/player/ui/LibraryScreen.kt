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
    Column(Modifier.fillMaxSize().background(s.page).statusBarsPadding()) {
        Row(Modifier.fillMaxWidth().padding(start = if (l.back) 8.dp else 20.dp, end = 12.dp, top = 8.dp), verticalAlignment = Alignment.CenterVertically) {
            if (l.back) IconButton(Icons.back, "Back", s.text, act::back)
            Column(Modifier.weight(1f)) {
                Txt(l.title, display(if (l.back) 24 else 32, s.text))
                if (l.detail.isNotEmpty()) Txt(l.detail, body(13, s.soft))
            }
            Box(Modifier.heightIn(min = 48.dp).clickable(role = Role.Button, onClick = act::options).padding(horizontal = 8.dp), Alignment.Center) {
                Txt(if (l.back) "Options" else "Folders and list options", body(14, s.accent, FontWeight.SemiBold))
            }
        }
        l.note?.let { Txt(it, body(13, s.warm), Modifier.fillMaxWidth().padding(horizontal = 20.dp, vertical = 4.dp)) }
        LazyColumn(Modifier.weight(1f).fillMaxWidth(), state) {
            item {
                Column(Modifier.padding(horizontal = 20.dp), verticalArrangement = Arrangement.spacedBy(8.dp)) {
                    l.groups.chunked(4).forEachIndexed { r, row ->
                        Row(horizontalArrangement = Arrangement.spacedBy(8.dp)) {
                            row.forEachIndexed { c, name -> Push(name, { act.group(r * 4 + c) }, Modifier.weight(1f), if (r * 4 + c == l.group) Look.Chosen else Look.Plain) }
                            repeat(4 - row.size) { Spacer(Modifier.weight(1f)) }
                        }
                    }
                    if (l.count > 0) Row(Modifier.padding(top = 8.dp, bottom = 8.dp), horizontalArrangement = Arrangement.spacedBy(8.dp)) {
                        if (l.picking) Push("With ${l.picked.size} picked", act::pickedMenu, Modifier.weight(2f), if (l.picked.isEmpty()) Look.Plain else Look.Filled)
                        else {
                            Push("Shuffle", act::shuffleAll, Modifier.weight(1f), Look.Filled)
                            Push("Play", act::playAll, Modifier.weight(1f))
                        }
                        Push(if (l.picking) "Done" else "Select", act::select, Modifier.weight(1f), if (l.picking) Look.Chosen else Look.Plain)
                    } else Spacer(Modifier.height(8.dp))
                }
            }
            items(l.lines, key = { "g" + it.key }) { GroupRowLine(it, act) }
            items(l.count) { i ->
                val row = l.row(i)
                if (row == null) Spacer(Modifier.fillMaxWidth().height(Pic[LocalLine.current] + Gap[LocalLine.current] * 2))
                else SongLine(row, row.id == l.playingId, if (l.picking) i in l.picked else null, { if (l.picking) act.pick(i) else act.play(i, row) }, { act.rowMenu(i, row) })
            }
            if (l.count == 0 && l.lines.isEmpty() && l.empty.isNotEmpty()) item {
                BasicTextBlock(l.empty, Modifier.padding(20.dp))
            }
        }
        MiniPlayer(p, player, onOpenPlayer)
        Column(Modifier.background(s.bar).navigationBarsPadding()) { BottomBar(Tab.Library, player::tab) }
    }
}

/** How tall the lines of a list are: 0 small, 1 normal, 2 large. */
val LocalLine = compositionLocalOf { 1 }
private val Pic = listOf(34.dp, 46.dp, 64.dp)
private val Gap = listOf(5.dp, 8.dp, 10.dp)

@Composable
fun BasicTextBlock(text: String, modifier: Modifier = Modifier) = Txt(text, body(15, LocalSkin.current.soft, line = 22.sp), modifier.fillMaxWidth(), lines = 40)

@Composable
fun GroupRowLine(g: GroupLine, act: LibraryActions) {
    val s = LocalSkin.current
    val n = LocalLine.current
    Row(Modifier.fillMaxWidth().clickable { act.open(g) }.padding(start = 20.dp, end = 4.dp, top = Gap[n], bottom = Gap[n]), verticalAlignment = Alignment.CenterVertically) {
        if (g.folder) Box(Modifier.size(Pic[n]), Alignment.Center) { Icon(Icons.folder, s.accent, 28.dp) } else Cover(g.art, Modifier.size(Pic[n]))
        Column(Modifier.weight(1f).padding(horizontal = 12.dp)) {
            Txt(g.title, body(if (n == 0) 15 else 17, s.text, FontWeight.SemiBold))
            Txt(g.detail, body(13, s.soft))
        }
        IconButton(Icons.more, "Menu for ${g.title}", s.soft, { act.lineMenu(g) }, size = 20.dp)
    }
}

@Composable
fun SongLine(row: SongRow, playing: Boolean, picked: Boolean?, onTap: () -> Unit, onMenu: () -> Unit) {
    val s = LocalSkin.current
    val n = LocalLine.current
    Row(
        Modifier.fillMaxWidth().background(if (playing || picked == true) s.raised else Color.Transparent)
            .clickable(onClick = onTap).padding(start = 20.dp, end = 4.dp, top = Gap[n], bottom = Gap[n]),
        verticalAlignment = Alignment.CenterVertically,
    ) {
        Cover(row.art, Modifier.size(Pic[n]))
        Column(Modifier.weight(1f).padding(horizontal = 12.dp)) {
            Txt(row.title, body(if (n == 0) 15 else 17, if (playing) s.accent else s.text, FontWeight.SemiBold))
            Txt(listOf(if (row.rating > 0) "★".repeat(row.rating) else "", row.artist, row.type).filter { it.isNotEmpty() }.joinToString(", "), body(13, s.soft))
        }
        if (row.lengthMs > 0) Txt(clock(row.lengthMs), body(13, s.soft))
        if (picked != null) Box(Modifier.size(48.dp), Alignment.Center) {
            Box(Modifier.size(24.dp).border(2.dp, if (picked) s.accent else s.idle, CircleShape), Alignment.Center) { if (picked) Icon(Icons.check, s.accent, 16.dp) }
        } else IconButton(Icons.more, "Menu for ${row.title}", s.soft, onMenu, size = 20.dp)
    }
}
