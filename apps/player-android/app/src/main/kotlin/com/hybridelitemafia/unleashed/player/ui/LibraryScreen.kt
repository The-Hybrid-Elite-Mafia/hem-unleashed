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

@Immutable
data class LibraryState(
    val title: String = "Library", val groups: List<String> = emptyList(), val group: Int = 0,
    val songs: List<SongRow> = emptyList(), val playingId: Long? = null, val picked: Set<Long> = emptySet(), val picking: Boolean = false,
)

interface LibraryActions {
    fun group(i: Int) {}
    fun play(row: SongRow) {}
    fun rowMenu(row: SongRow) {}
    fun pick(row: SongRow) {}
    fun shuffleAll() {}
    fun playAll() {}
    fun select() {}
    fun options() {}
}

@Composable
fun LibraryScreen(l: LibraryState, act: LibraryActions, p: PlayerState, player: PlayerActions, onOpenPlayer: () -> Unit) {
    val s = LocalSkin.current
    Column(Modifier.fillMaxSize().background(s.page).statusBarsPadding()) {
        Row(Modifier.fillMaxWidth().padding(start = 20.dp, end = 12.dp, top = 8.dp), verticalAlignment = Alignment.CenterVertically) {
            Txt(l.title, display(32, s.text), Modifier.weight(1f))
            Box(Modifier.heightIn(min = 48.dp).clickable(role = Role.Button, onClick = act::options).padding(horizontal = 8.dp), Alignment.Center) {
                Txt("Folders and list options", body(14, s.accent, FontWeight.SemiBold))
            }
        }
        LazyColumn(Modifier.weight(1f).fillMaxWidth()) {
            item {
                Column(Modifier.padding(horizontal = 20.dp), verticalArrangement = Arrangement.spacedBy(8.dp)) {
                    l.groups.chunked(4).forEachIndexed { r, row ->
                        Row(horizontalArrangement = Arrangement.spacedBy(8.dp)) {
                            row.forEachIndexed { c, name -> Push(name, { act.group(r * 4 + c) }, Modifier.weight(1f), if (r * 4 + c == l.group) Look.Chosen else Look.Plain) }
                            repeat(4 - row.size) { Spacer(Modifier.weight(1f)) }
                        }
                    }
                    Row(Modifier.padding(top = 8.dp, bottom = 8.dp), horizontalArrangement = Arrangement.spacedBy(8.dp)) {
                        Push("Shuffle all", act::shuffleAll, Modifier.weight(1f), Look.Filled)
                        Push("Play", act::playAll, Modifier.weight(1f))
                        Push(if (l.picking) "Done" else "Select", act::select, Modifier.weight(1f), if (l.picking) Look.Chosen else Look.Plain)
                    }
                }
            }
            items(l.songs, key = { it.id }) { SongLine(it, it.id == l.playingId, if (l.picking) it.id in l.picked else null, act) }
        }
        MiniPlayer(p, player, onOpenPlayer)
        Column(Modifier.background(s.bar).navigationBarsPadding()) { BottomBar(Tab.Library, player::tab) }
    }
}

@Composable
fun SongLine(row: SongRow, playing: Boolean, picked: Boolean?, act: LibraryActions) {
    val s = LocalSkin.current
    Row(
        Modifier.fillMaxWidth().background(if (playing || picked == true) s.raised else Color.Transparent)
            .clickable { if (picked != null) act.pick(row) else act.play(row) }.padding(start = 20.dp, end = 4.dp, top = 8.dp, bottom = 8.dp),
        verticalAlignment = Alignment.CenterVertically,
    ) {
        Cover(row.art, Modifier.size(46.dp))
        Column(Modifier.weight(1f).padding(horizontal = 12.dp)) {
            Txt(row.title, body(17, if (playing) s.accent else s.text, FontWeight.SemiBold))
            Txt(listOf(row.artist, row.type).filter { it.isNotEmpty() }.joinToString(", "), body(13, s.soft))
        }
        Txt(clock(row.lengthMs), body(13, s.soft))
        if (picked != null) Box(Modifier.size(48.dp), Alignment.Center) {
            Box(Modifier.size(24.dp).border(2.dp, if (picked) s.accent else s.idle, CircleShape), Alignment.Center) { if (picked) Icon(Icons.check, s.accent, 16.dp) }
        } else IconButton(Icons.more, "Menu for ${row.title}", s.soft, { act.rowMenu(row) }, size = 20.dp)
    }
}
