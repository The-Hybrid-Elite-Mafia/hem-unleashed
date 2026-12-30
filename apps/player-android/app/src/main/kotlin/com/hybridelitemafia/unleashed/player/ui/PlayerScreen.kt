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
import androidx.compose.ui.input.pointer.pointerInput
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

/** One of the buttons under the play button. */
class PlayerKey(val text: String, val on: Boolean = false, val act: () -> Unit)

@Immutable
data class PlayerState(
    val song: SongRow? = null, val playing: Boolean = false, val positionMs: Long = 0, val lengthMs: Long = 0,
    val format: String = "", val shape: FloatArray? = null, val rate: Rate = Rate.None,
    val visuals: Boolean = false, val hasVisuals: Boolean = false, val moving: Boolean = false, val sleep: String? = null, val repeat: String = "Repeat", val repeatOn: Boolean = false,
    val shuffle: String = "Shuffle", val shuffleOn: Boolean = false, val count: String = "",
    val keys: List<PlayerKey>? = null, // null: sleep, repeat and shuffle
    val rateStyle: Int = 0, val stars: Int = 0, val quote: String = "", val swipe: Boolean = true, val line: Boolean = false, // rate: 0 thumbs, 1 five stars, 2 nothing, 3 hearts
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
    fun coverTap() {}
    fun coverHold() {}
    fun tab(t: Tab) {}
}

@Composable
fun PlayerScreen(p: PlayerState, act: PlayerActions, keys: (@Composable () -> Unit)? = null, visual: (@Composable (Modifier) -> Unit)? = null) {
    if (LocalWide.current) Row(Modifier.fillMaxSize(), Arrangement.spacedBy(24.u)) {
        Column(Modifier.weight(1f).fillMaxHeight()) { Header(act); Stage(p, act, visual, Modifier.weight(1f).fillMaxWidth()); if (!p.visuals) Quote(p.quote) else keys?.invoke() }
        Column(Modifier.weight(1f).fillMaxHeight().verticalScroll(rememberScrollState())) {
            Controls(p, act)
            BottomBar(null, act::tab, Modifier.padding(top = 2.u))
        }
    } else BoxWithConstraints(Modifier.fillMaxSize()) {
        // Very short screens and very big words: everything scrolls, and the picture keeps a sensible size.
        val short = maxHeight < 1430.u + 60.dp
        Column(Modifier.fillMaxSize().then(if (short) Modifier.verticalScroll(rememberScrollState()) else Modifier)) {
            Header(act)
            Stage(p, act, visual, if (short) Modifier.fillMaxWidth().height(700.u) else Modifier.weight(1f).fillMaxWidth())
            if (p.visuals) keys?.invoke()
            Controls(p, act)
            if (!p.visuals) Quote(p.quote)
            BottomBar(null, act::tab)
        }
    }
}

@Composable
private fun Header(act: PlayerActions) = Row(Modifier.fillMaxWidth().padding(start = 24.u, bottom = 24.u), verticalAlignment = Alignment.CenterVertically) {
    Txt("UNLEASHED", body(17, LocalSkin.current.text, FontWeight.Bold), Modifier.weight(1f))
    RoundKey(Icons.lyrics, "Lyrics", act::lyrics)
    Spacer(Modifier.width(9.u))
    RoundKey(Icons.more, "Song menu", act::songMenu)
}

@Composable
private fun Stage(p: PlayerState, act: PlayerActions, visual: (@Composable (Modifier) -> Unit)?, modifier: Modifier) = Glass(modifier, over = true) {
    if (p.visuals && visual != null) { if (!p.moving) Cover(p.song?.art, Modifier.fillMaxSize(), small = false, line = false); visual(Modifier.fillMaxSize()) } // the cover stays until the first picture is there
    else {
        val far = with(androidx.compose.ui.platform.LocalDensity.current) { 56.dp.toPx() }
        Cover(p.song?.art, Modifier.fillMaxSize().then(if (p.song == null) Modifier else Modifier
            .combinedClickable(onClickLabel = "Tap the cover", onLongClickLabel = "Hold the cover", onLongClick = act::coverHold, onClick = act::coverTap)
            .then(if (!p.swipe) Modifier else Modifier.pointerInput(act, far) {
                var way = 0f
                detectHorizontalDragGestures(onDragStart = { way = 0f }, onDragEnd = { if (way < -far) act.next() else if (way > far) act.previous() }) { c, d -> way += d; c.consume() }
            }).semantics { contentDescription = "Cover" }), small = false, line = false)
    }
}

/** The line of the day. */
@Composable
private fun Quote(words: String) {
    if (words.isEmpty()) return
    Box(Modifier.fillMaxWidth().heightIn(min = 118.u).padding(horizontal = 40.u, vertical = 6.u), Alignment.Center) {
        Txt(words, body(13, LocalSkin.current.soft, FontWeight.Medium, 17.sp).merge(centered), lines = 2)
    }
}

@Composable
private fun Controls(p: PlayerState, act: PlayerActions) {
    val s = LocalSkin.current
    Row(Modifier.fillMaxWidth().padding(start = 8.u, top = if (LocalWide.current) 0.dp else 22.u), verticalAlignment = Alignment.CenterVertically) {
        Cover(p.song?.art, Modifier.size(157.u), rim = true)
        Column(Modifier.weight(1f).padding(start = 14.u, end = 6.u)) {
            Txt(p.song?.title ?: "Nothing playing", body(16, s.text, FontWeight.Bold))
            Txt(p.song?.artist ?: "Pick a song in the Library", body(13, s.soft, FontWeight.Medium))
            if (p.rateStyle == 1) Row(Modifier.offset(x = (-8).dp).semantics { stateDescription = "${p.stars} of 5 stars" }) {
                for (n in 1..5) Box(Modifier.size(34.dp, 40.dp).clickable(onClickLabel = "$n stars") { act.stars(if (n == p.stars) 0 else n) }, Alignment.Center) {
                    Txt(if (n <= p.stars) "★" else "☆", body(21, if (n <= p.stars) s.warm else s.soft), Modifier.semantics { contentDescription = "$n stars" })
                }
            }
        }
        if (p.rateStyle == 0 || p.rateStyle == 3) {
            RoundKey(if (p.rateStyle == 3) Icons.brokenHeart else Icons.dislike, "Dislike", { act.rate(if (p.rate == Rate.Dislike) Rate.None else Rate.Dislike) }, lit = p.rate == Rate.Dislike, tint = s.warm)
            Spacer(Modifier.width(9.u))
            RoundKey(if (p.rateStyle == 3) Icons.heart else Icons.like, "Like", { act.rate(if (p.rate == Rate.Like) Rate.None else Rate.Like) }, lit = p.rate == Rate.Like)
        }
    }
    val a = LocalArmor.current
    Glass(Modifier.fillMaxWidth().padding(top = 16.u).height(if (LocalWide.current) 156.u else 171.u), a.rimScreen, 40) {
        SongShape(p.shape, if (p.lengthMs > 0) p.positionMs.toFloat() / p.lengthMs else 0f, act::seek, Modifier.fillMaxSize().padding(horizontal = 6.u), enabled = p.lengthMs > 0)
    }
    Row(Modifier.fillMaxWidth().padding(horizontal = 30.u), verticalAlignment = Alignment.CenterVertically) {
        Txt(clock(p.positionMs), body(13, s.warm, FontWeight.Bold), Modifier.widthIn(min = 44.dp))
        Box(Modifier.weight(1f).clickable(onClickLabel = "Audio info", onClick = act::audioInfo).padding(vertical = 5.dp), Alignment.Center) {
            Txt(listOf(p.count, p.format).filter { it.isNotEmpty() }.joinToString("  ·  "), body(12, s.soft, FontWeight.Medium))
        }
        Box(Modifier.widthIn(min = 44.dp), Alignment.CenterEnd) { Txt(if (p.lengthMs > 0) clock(p.lengthMs) else "Live", body(13, s.text, FontWeight.Bold)) }
    }
    Row(Modifier.fillMaxWidth().padding(horizontal = 22.u), Arrangement.SpaceBetween, Alignment.CenterVertically) {
        RoundKey(Icons.previousGroup, "Previous album or folder", act::previousGroup)
        RoundKey(Icons.previous, "Previous song", act::previous, hole = 162)
        RoundKey(if (p.playing) Icons.pause else Icons.play, if (p.playing) "Pause" else "Play", act::playPause, hole = if (LocalWide.current) 205 else 245, lit = true, shift = if (p.playing) 0 else 8)
        RoundKey(Icons.next, "Next song", act::next, hole = 162)
        RoundKey(Icons.nextGroup, "Next album or folder", act::nextGroup)
    }
    Row(Modifier.fillMaxWidth().padding(top = if (LocalWide.current) 2.u else 12.u), Arrangement.spacedBy(10.u)) {
        val m = Modifier.weight(1f).height(maxOf(177.u, 48.dp))
        fun on(b: Boolean) = if (b) Look.Chosen else Look.Plain
        if (p.hasVisuals) Push("Visuals", act::visuals, m, on(p.visuals))
        if (p.keys != null) p.keys.take(4).forEach { k -> Push(k.text, k.act, m, on(k.on)) }
        else {
        Push(p.sleep ?: "Sleep", act::sleep, m, on(p.sleep != null))
        Push(p.repeat, act::repeat, m, on(p.repeatOn))
        Push(p.shuffle, act::shuffle, m, on(p.shuffleOn))
        }
    }
}

/** A thin line with the place in the song. Easy to hit: the part that feels a finger is much taller than the line. */
@Composable
private fun PlaceLine(at: Float, seek: (Float) -> Unit) {
    val s = LocalSkin.current
    val go by rememberUpdatedState(seek)
    Canvas(Modifier.fillMaxWidth().height(18.dp).semantics {
        contentDescription = "Place in the song"
        progressBarRangeInfo = ProgressBarRangeInfo(at.coerceIn(0f, 1f), 0f..1f)
        setProgress { go(it.coerceIn(0f, 1f)); true }
    }.pointerInput(Unit) {
        awaitEachGesture {
            val down = awaitFirstDown()
            // The system also hands small areas the touches near them. Those belong to the row, which opens the player.
            if (down.position.y < 0 || down.position.y > size.height) return@awaitEachGesture
            down.consume()
            waitForUpOrCancellation()?.let { it.consume(); go((it.position.x / size.width).coerceIn(0f, 1f)) }
        }
    }) {
        val y = size.height / 2; val w = 3.dp.toPx()
        drawLine(s.idle, Offset(w, y), Offset(size.width - w, y), w, StrokeCap.Round)
        if (at > 0) drawLine(s.accent, Offset(w, y), Offset(w + (size.width - 2 * w) * at.coerceIn(0f, 1f), y), w, StrokeCap.Round)
    }
}

/** The small player that sits above the four places on every other screen. */
@Composable
fun MiniPlayer(p: PlayerState, act: PlayerActions, onOpen: () -> Unit) {
    val s = LocalSkin.current
    if (p.song == null) return
    Row(Modifier.fillMaxWidth().clickable(onClickLabel = "Open the player", onClick = onOpen).padding(start = 8.u, top = 14.u, bottom = 14.u), verticalAlignment = Alignment.CenterVertically) {
        Cover(p.song.art, Modifier.size(155.u), rim = true)
        Column(Modifier.weight(1f).padding(start = 14.u, end = 6.u)) {
            if (p.line && p.lengthMs > 0) PlaceLine(p.positionMs.toFloat() / p.lengthMs, act::seek)
            Txt(p.song.title, body(15, s.text, FontWeight.Bold))
            Txt(if (p.lengthMs > 0) "${clock(p.positionMs)} of ${clock(p.lengthMs)}" else p.song.artist, body(13, s.soft, FontWeight.Medium))
        }
        RoundKey(if (p.playing) Icons.pause else Icons.play, if (p.playing) "Pause" else "Play", act::playPause, lit = p.playing, shift = if (p.playing) 0 else 4)
        Spacer(Modifier.width(9.u))
        RoundKey(Icons.next, "Next song", act::next)
    }
}
