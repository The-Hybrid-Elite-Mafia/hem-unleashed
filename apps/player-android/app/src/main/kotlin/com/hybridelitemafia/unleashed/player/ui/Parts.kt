// HEM Unleashed. Copyright (C) 2026 Hybrid Elite Mafia. GPL-3.0-or-later.
package com.hybridelitemafia.unleashed.player.ui

import androidx.compose.foundation.Canvas
import androidx.compose.foundation.interaction.MutableInteractionSource
import androidx.compose.foundation.interaction.collectIsPressedAsState
import androidx.compose.foundation.layout.ColumnScope
import androidx.compose.foundation.layout.WindowInsets
import androidx.compose.foundation.layout.ime
import androidx.compose.foundation.layout.offset
import androidx.compose.ui.draw.drawBehind
import androidx.compose.ui.geometry.Rect
import androidx.compose.ui.graphics.Shadow
import androidx.compose.ui.graphics.drawscope.rotate
import androidx.compose.ui.platform.LocalDensity
import androidx.compose.foundation.Image
import androidx.compose.foundation.background
import androidx.compose.foundation.border
import androidx.compose.foundation.clickable
import androidx.compose.foundation.gestures.awaitEachGesture
import androidx.compose.foundation.gestures.awaitFirstDown
import androidx.compose.foundation.gestures.detectTapGestures
import androidx.compose.foundation.gestures.detectVerticalDragGestures
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.defaultMinSize
import androidx.compose.foundation.layout.fillMaxHeight
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.shape.CircleShape
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.foundation.text.BasicText
import androidx.compose.foundation.text.TextAutoSize
import androidx.compose.runtime.Composable
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.setValue
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableFloatStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.rememberUpdatedState
import androidx.compose.runtime.setValue
import androidx.compose.runtime.staticCompositionLocalOf
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.geometry.CornerRadius
import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.geometry.Size
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.ColorFilter
import androidx.compose.ui.graphics.ImageBitmap
import androidx.compose.ui.graphics.vector.ImageVector
import androidx.compose.ui.input.pointer.pointerInput
import androidx.compose.ui.layout.ContentScale
import androidx.compose.ui.semantics.Role
import androidx.compose.ui.semantics.contentDescription
import androidx.compose.ui.semantics.progressBarRangeInfo
import androidx.compose.ui.semantics.role
import androidx.compose.ui.semantics.semantics
import androidx.compose.ui.semantics.setProgress
import androidx.compose.ui.semantics.stateDescription
import androidx.compose.ui.text.TextStyle
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.text.style.TextAlign
import androidx.compose.ui.text.style.TextOverflow
import androidx.compose.ui.unit.Dp
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import kotlin.math.PI
import kotlin.math.cos
import kotlin.math.max
import kotlin.math.roundToInt
import kotlin.math.sin

/** Gives the cover picture for a song, or null while there is none. */
val LocalArt = staticCompositionLocalOf<@Composable (key: String?, small: Boolean) -> ImageBitmap?> { { _, _ -> null } }

@Composable
fun Txt(text: String, style: TextStyle, modifier: Modifier = Modifier, lines: Int = 1) =
    BasicText(text, modifier, style, maxLines = lines, overflow = TextOverflow.Ellipsis)

@Composable
fun Icon(icon: ImageVector, color: Color, size: Dp, modifier: Modifier = Modifier) =
    Image(icon, null, if (size == Dp.Unspecified) modifier else modifier.size(size), colorFilter = ColorFilter.tint(color))

/** A bare picture to tap, for the small spots inside a list line. */
@Composable
fun IconButton(icon: ImageVector, label: String, color: Color, onClick: () -> Unit, modifier: Modifier = Modifier, box: Dp = 48.dp, size: Dp = 24.dp) =
    Box(modifier.size(box).clip(CircleShape).clickable(onClickLabel = label, role = Role.Button, onClick = onClick)
        .semantics { contentDescription = label }, Alignment.Center) { Icon(icon, color, size) }

private val LitCyan = Color(0xFFCFFBFF)
private val LitOrange = Color(0xFFFFE0A8)
private val Under = Shadow(Color.Black, Offset(0f, 3f), 4f)

enum class Look { Plain, Filled, Chosen, Alarm }

/** The one metal button used on every screen. Filled is the main thing to do, Chosen is the one that is on. */
@Composable
fun Push(text: String, onClick: () -> Unit, modifier: Modifier = Modifier, look: Look = Look.Plain, tint: Color = LocalSkin.current.accent, size: Int = 14, icon: ImageVector? = null) {
    val a = LocalArmor.current; val unit = LocalUnit.current
    val touch = remember { MutableInteractionSource() }
    val down by touch.collectIsPressedAsState()
    val orange = look == Look.Filled || look == Look.Alarm && tint == DarkSkin.warm || look == Look.Chosen && tint == DarkSkin.warm
    val lit = look != Look.Plain && (orange || look == Look.Chosen)
    val color = if (look == Look.Alarm) DarkSkin.alarm else if (!lit) DarkSkin.text else if (orange) LitOrange else LitCyan
    Box(
        modifier.defaultMinSize(minHeight = 48.dp).kept().drawBehind { key(a, if (!lit) a.button else if (orange) a.buttonOrange else a.buttonCyan, unit, down) }
            .clickable(touch, null, role = Role.Button, onClick = onClick).padding(horizontal = 44.u),
        Alignment.Center,
    ) {
        @Composable fun words(m: Modifier) = BasicText(text, m, body(size, color, FontWeight.SemiBold).copy(shadow = Under), maxLines = 1, softWrap = false, autoSize = TextAutoSize.StepBased(7.sp, size.sp, .5.sp))
        val sunk = Modifier.offset(y = if (down) 4.u else 0.dp)
        if (icon == null) words(sunk) else Row(sunk, Arrangement.spacedBy(18.u), Alignment.CenterVertically) { Icon(icon, color, 52.u); words(Modifier.weight(1f, false)) }
    }
}

/** A round metal button in its rim. `hole` is the size of the hole in units: 103 small, 162 middle, 245 big. */
@Composable
fun RoundKey(icon: ImageVector, label: String, onClick: () -> Unit, modifier: Modifier = Modifier, hole: Int = 103, lit: Boolean = false, tint: Color = DarkSkin.accent, shift: Int = 0) {
    val a = LocalArmor.current; val unit = LocalUnit.current
    val touch = remember { MutableInteractionSource() }
    val down by touch.collectIsPressedAsState()
    val small = hole < 130
    val around = if (small) hole * 139 / 103 else hole * 300 / 256
    val orange = tint == DarkSkin.warm
    Box(
        modifier.size(maxOf(around.u, 48.dp)).kept().drawBehind {
            val c = center; val r = (hole / 2f + 3) * unit
            whole(if (!lit) a.round else if (orange) a.roundOrange else a.roundCyan, Rect(c + Offset(0f, if (down) 4 * unit else 0f), r), if (down) Dim else null)
            rim(if (small) a.rimRoundSmall else a.rimRound, Rect(c, around * unit / 2), unit)
        }.clickable(touch, null, onClickLabel = label, role = Role.Button, onClick = onClick).semantics { contentDescription = label },
        Alignment.Center,
    ) { Icon(icon, if (!lit) DarkSkin.text else if (orange) LitOrange else LitCyan, (hole * 50 / 100).u, Modifier.offset(shift.u, if (down) 4.u else 0.dp)) }
}

@Composable
fun Toggle(on: Boolean, label: String, onChange: (Boolean) -> Unit, modifier: Modifier = Modifier) =
    Box(modifier.defaultMinSize(48.dp, 48.dp).clickable(remember { MutableInteractionSource() }, null, role = Role.Switch) { onChange(!on) }
        .semantics { contentDescription = label; stateDescription = if (on) "On" else "Off" }, Alignment.Center) { SwitchArt(on) }

/** The cover of a song. With a rim it sits in the plate; without one it lies behind glass, with two thin lines around it. */
@Composable
fun Cover(key: String?, modifier: Modifier, small: Boolean = true, rim: Boolean = false, line: Boolean = true) {
    val s = LocalSkin.current
    val art = LocalArt.current(key, small)
    val a = LocalArmor.current; val unit = LocalUnit.current
    val shape = RoundedCornerShape(if (line) 20.u else 0.dp)
    Box(modifier, Alignment.Center) {
        val inside = if (rim) Modifier.padding(19.u).clip(RoundedCornerShape(24.u)) else if (line) Modifier.border(1.dp, s.line, shape).padding(5.u).clip(shape).border(1.dp, s.idle, shape) else Modifier
        Box(Modifier.fillMaxSize().then(inside).background(if (s.light) s.well else Color(0xFF12151C)), Alignment.Center) {
            if (art != null) Image(art, null, Modifier.fillMaxSize(), contentScale = ContentScale.Crop)
            else Icon(Icons.note, if (s.light) s.idle else Color(0xFF5A6474), Dp.Unspecified, Modifier.fillMaxSize(if (small) .5f else .46f))
        }
        if (rim) Canvas(Modifier.matchParentSize()) { rim(a.rimSquare, Rect(Offset.Zero, size), unit) }
    }
}

/** The song's own shape, used as the seek bar. Drag or tap to move. */
@Composable
fun SongShape(shape: FloatArray?, at: Float, onSeek: (Float) -> Unit, modifier: Modifier = Modifier, enabled: Boolean = true) {
    val s = LocalSkin.current
    val unit = LocalUnit.current
    var drag by remember { mutableFloatStateOf(-1f) }
    val seek by rememberUpdatedState(onSeek)
    Canvas(
        modifier.semantics {
            contentDescription = "Place in the song"
            progressBarRangeInfo = androidx.compose.ui.semantics.ProgressBarRangeInfo(at, 0f..1f)
            setProgress { seek(it.coerceIn(0f, 1f)); true }
        }.pointerInput(enabled) {
            if (!enabled) return@pointerInput
            awaitEachGesture {
                val d = awaitFirstDown()
                drag = (d.position.x / size.width).coerceIn(0f, 1f)
                d.consume()
                while (true) {
                    val e = awaitPointerEvent().changes.first()
                    drag = (e.position.x / size.width).coerceIn(0f, 1f)
                    e.consume()
                    if (!e.pressed) break
                }
                seek(drag)
                drag = -1f
            }
        },
    ) {
        val pos = if (drag >= 0) drag else at
        val n = max(1, (size.width / (11.6f * unit)).toInt())
        val step = size.width / n
        val w = step * .62f
        for (i in 0 until n) {
            // The loudest point in this slice of the song. No shape yet means a thin flat line.
            var v = 0f
            if (shape != null && shape.isNotEmpty()) {
                val a = i * shape.size / n
                val b = max(a + 1, (i + 1) * shape.size / n)
                for (k in a until minOf(b, shape.size)) v = max(v, shape[k])
            }
            val h = max(4 * unit, v.coerceIn(0f, 1f) * size.height * .9f)
            val x = i * step + (step - w) / 2
            drawRect(if (x + w / 2 < pos * size.width) s.accent else s.idle, Offset(x, (size.height - h) / 2), Size(w, h))
        }
        val x = (pos * size.width).coerceIn(2.5f * unit, size.width - 2.5f * unit)
        drawRect(s.warm, Offset(x - 2.5f * unit, 0f), Size(5 * unit, size.height))
    }
}

private val TickOff = Color(0xFF3A424F)

/** A knob: drag up or down to turn, double tap to reset, long press to type a number. */
@Composable
fun Knob(
    label: String, value: String, turn: Float, onTurn: (Float) -> Unit, modifier: Modifier = Modifier,
    size: Int = 340, tint: Color = DarkSkin.warm, onReset: () -> Unit = {}, onType: () -> Unit = {},
) {
    val s = LocalSkin.current
    val now by rememberUpdatedState(turn)
    val change by rememberUpdatedState(onTurn)
    val reset by rememberUpdatedState(onReset)
    val type by rememberUpdatedState(onType)
    val a = LocalArmor.current; val unit = LocalUnit.current
    Column(
        modifier.semantics(mergeDescendants = true) {
            contentDescription = label
            stateDescription = value
            setProgress { change(it.coerceIn(0f, 1f)); true }
            progressBarRangeInfo = androidx.compose.ui.semantics.ProgressBarRangeInfo(turn, 0f..1f)
        },
        horizontalAlignment = Alignment.CenterHorizontally,
    ) {
        Txt(label, body(13, s.soft))
        Canvas(
            Modifier.size(size.u).kept()
                .pointerInput(Unit) {
                    val full = 220.dp.toPx()
                    var t = 0f
                    detectVerticalDragGestures(onDragStart = { t = now }) { c, d ->
                        c.consume()
                        t = (t - d / full).coerceIn(0f, 1f)
                        change(t)
                    }
                }
                .pointerInput(Unit) { detectTapGestures(onDoubleTap = { reset() }, onLongPress = { type() }) },
        ) {
            // The body stays still, so its shine does too. Only the lit line turns.
            val u = size * unit / 340
            val c = center
            rim(a.rimRound, Rect(Offset(c.x - 150 * u, c.y - 145 * u), Size(301 * u, 291 * u)), unit)
            val k = .655f * u
            val at = Rect(Offset(c.x - 183 * k, c.y - 177 * k), Size(365 * k, 377 * k))
            whole(a.knob, at)
            val line = if (tint == DarkSkin.accent) a.knobCyan else a.knobOrange
            rotate(-135 + 270 * turn, c) { whole(line, Rect(at.topLeft, Size(366 * k, 354 * k))) }
            for (i in 0..30) {
                val d = (-225 + 9 * i) * PI / 180
                fun ray(r: Float) = Offset(c.x + (r * u * cos(d)).toFloat(), c.y + (r * u * sin(d)).toFloat())
                drawLine(if (i / 30f <= turn + .001f) tint else TickOff, ray(150f), ray(163f), 4 * u)
            }
        }
        Txt(value, body(13, s.text, FontWeight.SemiBold))
    }
}

private val SlotDark = Color(0xFF07090E)

/** One slider of the equalizer. Drag the cap; tap above or below it for a small step. */
@Composable
fun Fader(name: String, shown: String, value: Float, range: Float, step: Float, onChange: (Float) -> Unit, modifier: Modifier = Modifier, tint: Color = DarkSkin.warm, ticks: Boolean = true) {
    val s = LocalSkin.current
    val now by rememberUpdatedState(value)
    val change by rememberUpdatedState(onChange)
    val a = LocalArmor.current; val unit = LocalUnit.current
    Column(
        modifier.semantics(mergeDescendants = true) {
            contentDescription = "$name hertz"
            stateDescription = "$shown decibels"
            progressBarRangeInfo = androidx.compose.ui.semantics.ProgressBarRangeInfo(value, -range..range)
            setProgress { change(it.coerceIn(-range, range)); true }
        },
        horizontalAlignment = Alignment.CenterHorizontally,
    ) {
        Txt(shown, body(13, if (value == 0f) s.text else tint, FontWeight.SemiBold))
        Canvas(
            Modifier.weight(1f).fillMaxWidth().drawBehind { // the lines reach past the slider's own box
                val top = 116 * unit
                if (ticks) for (i in 0..12) {
                    val y = top + (size.height - 2 * top) * i / 12
                    drawLine(TickOff, Offset(center.x + 44 * unit, y), Offset(center.x + (if (i % 3 == 0) 66 else 62) * unit, y), 3 * unit)
                }
            }.kept().pointerInput(range) {
                awaitEachGesture {
                    val d = awaitFirstDown()
                    val end = 116 * unit
                    val travel = size.height - 2 * end
                    val capAt = end + travel * (0.5f - now / (2 * range))
                    val onCap = kotlin.math.abs(d.position.y - capAt) < max(92 * unit, 24.dp.toPx())
                    val start = now
                    var moved = false
                    while (true) {
                        val e = awaitPointerEvent().changes.first()
                        val dy = e.position.y - d.position.y
                        if (!moved && kotlin.math.abs(dy) > viewConfiguration.touchSlop / 2) moved = true
                        if (moved) {
                            change((start - dy / travel * 2 * range).coerceIn(-range, range))
                            e.consume()
                        }
                        if (!e.pressed) break
                    }
                    if (!moved && !onCap) change((now + if (d.position.y < capAt) step else -step).coerceIn(-range, range))
                }
            },
        ) {
            val top = 116 * unit
            val travel = size.height - 2 * top
            val x = size.width / 2
            drawRoundRect(SlotDark, Offset(x - 32 * unit, 15 * unit), Size(64 * unit, size.height - 30 * unit), CornerRadius(32 * unit))
            val y = top + travel * (0.5f - value / (2 * range))
            val mid = top + travel / 2
            drawLine(tint, Offset(x, mid), Offset(x, y), 10 * unit)
            rim(a.rimSlot, Rect(Offset(x - 47 * unit, 0f), Size(94 * unit, size.height)), unit)
            whole(if (tint == DarkSkin.accent) a.capCyan else a.capOrange, Rect(Offset(x - 42 * unit, y - 92 * unit), Size(84 * unit, 184 * unit)))
        }
        Txt(name, body(13, s.soft))
    }
}

/** A sideways slider. from is where the colored part starts (0 to 1). */
@Composable
fun Slide(label: String, value: Float, onChange: (Float) -> Unit, modifier: Modifier = Modifier, from: Float = 0f, tint: Color = DarkSkin.accent) {
    val a = LocalArmor.current; val unit = LocalUnit.current
    val change by rememberUpdatedState(onChange)
    Canvas(
        modifier.height(48.dp).semantics(mergeDescendants = true) { // a control of its own, also inside something that can be tapped
            contentDescription = label
            progressBarRangeInfo = androidx.compose.ui.semantics.ProgressBarRangeInfo(value, 0f..1f)
            setProgress { change(it.coerceIn(0f, 1f)); true }
        }.pointerInput(Unit) {
            awaitEachGesture {
                val d = awaitFirstDown()
                val pad = 85 * unit
                fun at(x: Float) = ((x - pad) / (size.width - 2 * pad)).coerceIn(0f, 1f)
                var moved = false
                while (true) {
                    val e = awaitPointerEvent().changes.first()
                    if (kotlin.math.abs(e.position.x - d.position.x) > viewConfiguration.touchSlop / 2) moved = true
                    if (moved) { change(at(e.position.x)); e.consume() }
                    if (!e.pressed) break
                }
                if (!moved) change(at(d.position.x))
            }
        },
    ) {
        val pad = 85 * unit
        val y = size.height / 2
        val run = size.width - 2 * pad
        drawRoundRect(SlotDark, Offset(15 * unit, y - 26 * unit), Size(size.width - 30 * unit, 52 * unit), CornerRadius(26 * unit))
        drawLine(tint, Offset(pad + run * from, y), Offset(pad + run * value, y), 10 * unit)
        rim(a.rimSlotWide, Rect(Offset(0f, y - 41 * unit), Size(size.width, 82 * unit)), unit)
        whole(if (tint == DarkSkin.warm) a.wideOrange else a.wideCyan, Rect(Offset(pad + run * value - 67 * unit, y - 33 * unit), Size(134 * unit, 66 * unit)))
    }
}

enum class Tab(val title: String) { Library("Library"), Eq("EQ"), Search("Search"), Menu("Menu") }

/** How far something has come, as a lit strip in a slot. */
@Composable
fun Progress(part: Float, modifier: Modifier = Modifier) {
    val a = LocalArmor.current; val unit = LocalUnit.current
    Canvas(modifier.fillMaxWidth().height(82.u)) {
        val y = size.height / 2
        drawRoundRect(SlotDark, Offset(15 * unit, y - 26 * unit), Size(size.width - 30 * unit, 52 * unit), CornerRadius(26 * unit))
        drawLine(DarkSkin.accent, Offset(44 * unit, y), Offset(44 * unit + (size.width - 88 * unit) * part.coerceIn(0f, 1f), y), 12 * unit)
        rim(a.rimSlotWide, Rect(Offset.Zero, size), unit)
    }
}

/** The four places of the app: a row at the bottom, or two by two beside a sideways screen. */
@Composable
fun BottomBar(current: Tab?, onTab: (Tab) -> Unit, modifier: Modifier = Modifier, square: Boolean = false) =
    Column(modifier.fillMaxWidth()) {
        Tab.entries.chunked(if (square) 2 else 4).forEach { row ->
            Row(Modifier.fillMaxWidth(), Arrangement.spacedBy(20.u)) {
                row.forEach { t -> Push(t.title, { onTab(t) }, Modifier.weight(1f).height(maxOf(179.u, 48.dp)), if (t == current) Look.Chosen else Look.Plain, if (t == Tab.Eq) DarkSkin.warm else DarkSkin.accent) }
            }
        }
    }

/**
 * How high the keyboard stands, in pixels. When a page changes while the keyboard is going away, its last height can stay behind
 * (seen on Android 8), and the bottom row would stay hidden. So while there is a height, the window itself is asked now and then.
 */
@Composable
fun keyboard(): Int {
    val high = WindowInsets.ime.getBottom(LocalDensity.current)
    val view = androidx.compose.ui.platform.LocalView.current
    var gone by remember { mutableStateOf(false) }
    LaunchedEffect(high) {
        gone = false
        while (high > 0) {
            kotlinx.coroutines.delay(400)
            gone = androidx.core.view.ViewCompat.getRootWindowInsets(view)?.isVisible(androidx.core.view.WindowInsetsCompat.Type.ime()) == false
        }
    }
    return if (gone) 0 else high
}

/** A screen on the plate: its own content, the small player, and the four places. */
@Composable
fun Plate(tab: Tab?, onTab: (Tab) -> Unit, mini: @Composable () -> Unit, content: @Composable ColumnScope.() -> Unit) {
    if (LocalWide.current) Row(Modifier.fillMaxSize(), Arrangement.spacedBy(24.u)) {
        Column(Modifier.weight(1f).fillMaxHeight(), content = content)
        Column(Modifier.weight(.46f).fillMaxHeight(), Arrangement.SpaceBetween) { mini(); BottomBar(tab, onTab, square = true) }
    } else Column(Modifier.fillMaxSize()) {
        Column(Modifier.weight(1f).fillMaxWidth(), content = content)
        // While something is being typed, the room belongs to the words.
        if (keyboard() == 0) { mini(); BottomBar(tab, onTab) }
    }
}

fun clock(ms: Long): String {
    val t = max(0, ms) / 1000
    return if (t >= 3600) "%d:%02d:%02d".format(t / 3600, t / 60 % 60, t % 60) else "%d:%02d".format(t / 60, t % 60)
}
fun hz(f: Double): String = when {
    f < 1000 -> "${f.roundToInt()}"
    else -> (f / 1000).let { if (it % 1.0 < 0.05 || it >= 10) "${it.roundToInt()}K" else "%.1fK".format(it) }
}
fun signed(v: Float, digits: Int = 0): String =
    if (kotlin.math.abs(v) < 0.5 * Math.pow(10.0, -digits.toDouble())) "0" else "%+.${digits}f".format(v)
val centered = TextStyle(textAlign = TextAlign.Center)
