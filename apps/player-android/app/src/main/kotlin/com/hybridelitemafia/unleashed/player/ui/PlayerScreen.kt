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
import androidx.compose.ui.layout.layout
import androidx.compose.ui.semantics.*
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.unit.*

@Immutable
data class SongRow(
    val id: Long, val title: String, val artist: String, val album: String = "", val lengthMs: Long = 0,
    val type: String = "", val art: String? = null, val rating: Int = 0,
)

enum class Rate { None, Like, Dislike }

@Immutable
data class PlayerState(
    val song: SongRow? = null, val playing: Boolean = false, val positionMs: Long = 0, val lengthMs: Long = 0,
    val format: String = "", val shape: FloatArray? = null, val rate: Rate = Rate.None,
    val visuals: Boolean = false, val hasVisuals: Boolean = false, val sleep: String? = null, val repeat: String = "Repeat", val repeatOn: Boolean = false,
    val shuffle: String = "Shuffle", val shuffleOn: Boolean = false, val count: String = "",
    val rateStyle: Int = 0, val stars: Int = 0, // 0 thumbs, 1 five stars, 2 nothing
)

/** What the player screen can ask for. */
interface PlayerActions {
    fun playPause() {}
    fun next() {}
    fun previous() {}
    fun nextGroup() {}
    fun previousGroup() {}
    fun seek(to: Float) {}
    fun rate(r: Rate) {}
    fun stars(n: Int) {}
    fun visuals() {}
    fun visualsMenu() {}
    fun sleep() {}
    fun repeat() {}
    fun shuffle() {}
    fun lyrics() {}
    fun songMenu() {}
    fun audioInfo() {}
    fun tab(t: Tab) {}
}

@Composable
fun PlayerScreen(p: PlayerState, act: PlayerActions, visual: (@Composable (Modifier) -> Unit)? = null) {
    val s = LocalSkin.current
    BoxWithConstraints(Modifier.fillMaxSize().background(s.page)) {
        val wide = maxWidth > maxHeight
        val screen = maxHeight
        if (wide) Row(Modifier.fillMaxSize()) {
            Stage(p, act, visual, Modifier.weight(1f).fillMaxHeight())
            Column(Modifier.width(400.dp).fillMaxHeight().background(s.panel).verticalScroll(rememberScrollState()).windowInsetsPadding(WindowInsets.systemBars)) {
                Controls(p, act, tight = true)
                BottomBar(null, act::tab)
            }
        } else Column(Modifier.fillMaxSize()) {
            // The picture gets all the room that is left, and runs on under the rounded top edge of the sheet.
            Stage(p, act, visual, Modifier.weight(1f).fillMaxWidth().layout { m, c ->
                val under = 24.dp.roundToPx()
                val got = m.measure(c.copy(minHeight = c.maxHeight + under, maxHeight = c.maxHeight + under))
                layout(got.width, c.maxHeight) { got.place(0, 0) }
            })
            Column(Modifier.fillMaxWidth()) {
                val round = RoundedCornerShape(topStart = 22.dp, topEnd = 22.dp)
                Column(Modifier.fillMaxWidth().clip(round).background(s.edge).padding(top = 1.dp).clip(round).background(s.panel)) {
                    Controls(p, act, tight = screen < 740.dp)
                }
                Column(Modifier.background(s.bar).navigationBarsPadding()) { BottomBar(null, act::tab) }
            }
        }
    }
}

@Composable
private fun Stage(p: PlayerState, act: PlayerActions, visual: (@Composable (Modifier) -> Unit)?, modifier: Modifier) {
    val s = DarkSkin  // words here lie on a picture, so they stay light on dark in every skin
    Box(modifier.background(s.well)) {
        if (p.visuals && visual != null) visual(Modifier.fillMaxSize())
        else Cover(p.song?.art, Modifier.fillMaxSize(), small = false, corner = 0.dp)
        // Keeps the words on top readable over any picture.
        Box(Modifier.fillMaxWidth().height(130.dp).background(Brush.verticalGradient(listOf(s.page.copy(alpha = .8f), Color.Transparent))))
        Row(Modifier.fillMaxWidth().statusBarsPadding().padding(start = 20.dp, end = 12.dp, top = 8.dp), verticalAlignment = Alignment.CenterVertically) {
            Txt("HEM UNLEASHED", display(17, s.text, FontWeight.ExtraBold), Modifier.weight(1f))
            IconButton(Icons.lyrics, "Lyrics", s.text, act::lyrics, size = 22.dp)
            IconButton(Icons.more, "Song menu", s.text, act::songMenu, size = 22.dp)
        }
    }
}

@Composable
private fun Controls(p: PlayerState, act: PlayerActions, tight: Boolean) {
    val s = LocalSkin.current
    Row(Modifier.fillMaxWidth().padding(start = 20.dp, end = 10.dp, top = if (tight) 12.dp else 18.dp), verticalAlignment = Alignment.CenterVertically) {
        Cover(p.song?.art, Modifier.size(64.dp))
        Column(Modifier.weight(1f).padding(start = 14.dp)) {
            Txt(p.song?.title ?: "Nothing playing", display(27, s.text))
            Txt(p.song?.artist ?: "Pick a song in the Library", body(15, s.soft))
            if (p.rateStyle == 1) Row(Modifier.offset(x = (-8).dp).semantics { stateDescription = "${p.stars} of 5 stars" }) {
                for (n in 1..5) Box(Modifier.size(34.dp, 40.dp).clickable(onClickLabel = "$n stars") { act.stars(if (n == p.stars) 0 else n) }, Alignment.Center) {
                    Txt(if (n <= p.stars) "★" else "☆", body(21, if (n <= p.stars) s.warm else s.soft), Modifier.semantics { contentDescription = "$n stars" })
                }
            }
        }
        if (p.rateStyle == 0) IconButton(if (p.rate == Rate.Dislike) Icons.dislike else Icons.dislikeOff, "Dislike", if (p.rate == Rate.Dislike) s.warm else s.soft,
            { act.rate(if (p.rate == Rate.Dislike) Rate.None else Rate.Dislike) })
        if (p.rateStyle == 0) IconButton(if (p.rate == Rate.Like) Icons.like else Icons.likeOff, "Like", if (p.rate == Rate.Like) s.accent else s.soft,
            { act.rate(if (p.rate == Rate.Like) Rate.None else Rate.Like) })
    }
    Column(Modifier.padding(start = 20.dp, end = 20.dp, top = if (tight) 8.dp else 16.dp)) {
        SongShape(p.shape, if (p.lengthMs > 0) p.positionMs.toFloat() / p.lengthMs else 0f, act::seek,
            Modifier.fillMaxWidth().height(if (tight) 48.dp else 62.dp), enabled = p.lengthMs > 0)
        Row(Modifier.fillMaxWidth().heightIn(min = 32.dp), verticalAlignment = Alignment.CenterVertically) {
            Txt(clock(p.positionMs), body(13, s.warm, FontWeight.SemiBold), Modifier.width(60.dp))
            Box(Modifier.weight(1f).clickable(onClickLabel = "Audio info", onClick = act::audioInfo).padding(vertical = 6.dp), Alignment.Center) {
                Txt(listOf(p.count, p.format).filter { it.isNotEmpty() }.joinToString("  ·  "), body(13, s.soft))
            }
            Box(Modifier.width(60.dp), Alignment.CenterEnd) { Txt(if (p.lengthMs > 0) clock(p.lengthMs) else "Live", body(13, s.soft)) }
        }
    }
    Row(Modifier.fillMaxWidth().padding(start = 14.dp, end = 14.dp, top = if (tight) 0.dp else 8.dp), Arrangement.SpaceBetween, Alignment.CenterVertically) {
        IconButton(Icons.previousGroup, "Previous album or folder", s.soft, act::previousGroup)
        IconButton(Icons.previous, "Previous song", s.text, act::previous, box = 56.dp, size = 30.dp)
        Box(
            Modifier.size(84.dp).border(1.dp, s.idle, CircleShape).padding(5.dp).clip(CircleShape).background(s.accent)
                .clickable(role = Role.Button, onClick = act::playPause).semantics { contentDescription = if (p.playing) "Pause" else "Play" },
            Alignment.Center,
        ) { Icon(if (p.playing) Icons.pause else Icons.play, s.onAccent, 34.dp, if (p.playing) Modifier else Modifier.padding(start = 4.dp)) }
        IconButton(Icons.next, "Next song", s.text, act::next, box = 56.dp, size = 30.dp)
        IconButton(Icons.nextGroup, "Next album or folder", s.soft, act::nextGroup)
    }
    Row(Modifier.fillMaxWidth().padding(start = 14.dp, end = 14.dp, top = 6.dp, bottom = if (tight) 4.dp else 12.dp).height(48.dp)) {
        fun c(on: Boolean) = body(13, if (on) s.accent else s.soft, FontWeight.Medium)
        if (p.hasVisuals) Cell(act::visuals) { Txt("Visuals", c(p.visuals)) }
        Cell(act::sleep) { Txt(p.sleep ?: "Sleep", c(p.sleep != null)) }
        Cell(act::repeat) { Txt(p.repeat, c(p.repeatOn)) }
        Cell(act::shuffle) { Txt(p.shuffle, c(p.shuffleOn)) }
    }
}

/** The small player that sits above the bottom bar on every other screen. */
@Composable
fun MiniPlayer(p: PlayerState, act: PlayerActions, onOpen: () -> Unit) {
    val s = LocalSkin.current
    if (p.song == null) return
    Column(Modifier.fillMaxWidth().background(s.panel).clickable(onClickLabel = "Open the player", onClick = onOpen)) {
        Box(Modifier.fillMaxWidth().height(3.dp).background(s.line)) {
            Box(Modifier.fillMaxHeight().fillMaxWidth(if (p.lengthMs > 0) (p.positionMs.toFloat() / p.lengthMs).coerceIn(0f, 1f) else 0f).background(s.accent))
        }
        Row(Modifier.fillMaxWidth().padding(start = 20.dp, end = 8.dp, top = 9.dp, bottom = 9.dp), verticalAlignment = Alignment.CenterVertically) {
            Cover(p.song.art, Modifier.size(46.dp))
            Column(Modifier.weight(1f).padding(horizontal = 12.dp)) {
                Txt(p.song.title, body(16, s.text, FontWeight.SemiBold))
                Txt(if (p.lengthMs > 0) "${clock(p.positionMs)} of ${clock(p.lengthMs)}" else p.song.artist, body(13, s.soft))
            }
            IconButton(if (p.playing) Icons.pause else Icons.play, if (p.playing) "Pause" else "Play", s.accent, act::playPause, size = 26.dp)
            IconButton(Icons.next, "Next song", s.text, act::next, size = 24.dp)
        }
    }
}
