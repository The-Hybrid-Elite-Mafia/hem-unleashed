// HEM Unleashed. Copyright (C) 2026 Hybrid Elite Mafia. GPL-3.0-or-later.
package com.hybridelitemafia.unleashed.player.ui

import androidx.compose.foundation.Canvas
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
import androidx.compose.foundation.layout.RowScope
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
import androidx.compose.ui.graphics.StrokeCap
import androidx.compose.ui.graphics.drawscope.Stroke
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
    Image(icon, null, modifier.size(size), colorFilter = ColorFilter.tint(color))

@Composable
fun IconButton(icon: ImageVector, label: String, color: Color, onClick: () -> Unit, modifier: Modifier = Modifier, box: Dp = 48.dp, size: Dp = 24.dp) =
    Box(modifier.size(box).clip(CircleShape).clickable(onClickLabel = label, role = Role.Button, onClick = onClick)
        .semantics { contentDescription = label }, Alignment.Center) { Icon(icon, color, size) }

enum class Look { Plain, Filled, Chosen, Alarm }

/** The one button shape used on every screen. */
@Composable
fun Push(text: String, onClick: () -> Unit, modifier: Modifier = Modifier, look: Look = Look.Plain, tint: Color = LocalSkin.current.accent) {
    val s = LocalSkin.current
    val shape = RoundedCornerShape(10.dp)
    val color = when (look) { Look.Filled -> s.onAccent; Look.Chosen -> tint; Look.Alarm -> s.alarm; Look.Plain -> s.text }
    val edge = when (look) { Look.Chosen -> tint; Look.Alarm -> s.alarm; Look.Filled -> tint; Look.Plain -> s.edge }
    Box(
        modifier.defaultMinSize(minHeight = 48.dp).clip(shape).background(if (look == Look.Filled) tint else s.panel).border(1.dp, edge, shape)
            .clickable(role = Role.Button, onClick = onClick).padding(horizontal = 6.dp),
        Alignment.Center,
    ) { BasicText(text, style = body(14, color, FontWeight.SemiBold), maxLines = 1, softWrap = false, autoSize = TextAutoSize.StepBased(9.sp, 14.sp, .5.sp)) }
}

@Composable
fun Toggle(on: Boolean, label: String, onChange: (Boolean) -> Unit, modifier: Modifier = Modifier, tint: Color = LocalSkin.current.accent) {
    val s = LocalSkin.current
    Box(modifier.size(56.dp, 48.dp).clickable(role = Role.Switch) { onChange(!on) }
        .semantics { contentDescription = label; stateDescription = if (on) "On" else "Off" }, Alignment.Center) {
        Box(Modifier.size(50.dp, 28.dp).clip(CircleShape).background(if (on) tint else s.idle).padding(4.dp)) {
            Box(Modifier.size(20.dp).align(if (on) Alignment.CenterEnd else Alignment.CenterStart).background(if (on) s.onAccent else s.text, CircleShape))
        }
    }
}

@Composable
fun Cover(key: String?, modifier: Modifier, small: Boolean = true, corner: Dp = 8.dp) {
    val s = LocalSkin.current
    val art = LocalArt.current(key, small)
    val shape = RoundedCornerShape(corner)
    Box(modifier.clip(shape).background(s.well).then(if (corner > 0.dp) Modifier.border(1.dp, s.edge, shape) else Modifier), Alignment.Center) {
        if (art != null) Image(art, null, Modifier.fillMaxSize(), contentScale = ContentScale.Crop)
        else Icon(Icons.note, s.idle, if (small) 22.dp else 72.dp)
    }
}

/** The song's own shape, used as the seek bar. Drag or tap to move. */
@Composable
fun SongShape(shape: FloatArray?, at: Float, onSeek: (Float) -> Unit, modifier: Modifier = Modifier, enabled: Boolean = true) {
    val s = LocalSkin.current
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
        val step = 5.dp.toPx()
        val n = max(1, (size.width / step).toInt())
        val w = 3.dp.toPx()
        val gap = if (n > 1) (size.width - w) / (n - 1) else 0f
        val here = (pos * n).toInt().coerceIn(0, n - 1)
        for (i in 0 until n) {
            // The loudest point in this slice of the song. No shape yet means a thin flat line.
            var v = 0f
            if (shape != null && shape.isNotEmpty()) {
                val a = i * shape.size / n
                val b = max(a + 1, (i + 1) * shape.size / n)
                for (k in a until minOf(b, shape.size)) v = max(v, shape[k])
            }
            val h = max(3.dp.toPx(), v.coerceIn(0f, 1f) * size.height)
            drawRoundRect(
                if (i == here) s.warm else if (i < here) s.accent else s.idle,
                Offset(i * gap, (size.height - h) / 2), Size(w, h), CornerRadius(w / 2),
            )
        }
    }
}

/** A knob: drag up or down to turn, double tap to reset, long press to type a number. */
@Composable
fun Knob(
    label: String, value: String, turn: Float, onTurn: (Float) -> Unit, modifier: Modifier = Modifier,
    size: Dp = 64.dp, from: Float = 0f, tint: Color = LocalSkin.current.warm, onReset: () -> Unit = {}, onType: () -> Unit = {},
) {
    val s = LocalSkin.current
    val now by rememberUpdatedState(turn)
    val change by rememberUpdatedState(onTurn)
    val reset by rememberUpdatedState(onReset)
    val type by rememberUpdatedState(onType)
    Column(
        modifier.semantics(mergeDescendants = true) {
            contentDescription = label
            stateDescription = value
            setProgress { change(it.coerceIn(0f, 1f)); true }
            progressBarRangeInfo = androidx.compose.ui.semantics.ProgressBarRangeInfo(turn, 0f..1f)
        },
        horizontalAlignment = Alignment.CenterHorizontally, verticalArrangement = Arrangement.spacedBy(4.dp),
    ) {
        Txt(label, body(13, s.soft))
        Canvas(
            Modifier.size(size)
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
            val u = this.size.minDimension / 100f
            val c = center
            val ring = Stroke(6 * u)
            val o = Offset(c.x - 43 * u, c.y - 43 * u)
            val d = Size(86 * u, 86 * u)
            drawArc(s.line, 135f, 270f, false, o, d, style = ring)
            drawArc(tint, 135f + 270f * from, 270f * (turn - from), false, o, d, style = ring)
            drawCircle(s.edge, 35 * u, c, style = Stroke(1.5f * u))
            drawCircle(s.raised, 34 * u, c)
            fun ray(deg: Double, r: Float) = Offset(c.x + (r * u * cos(deg * PI / 180)).toFloat(), c.y + (r * u * sin(deg * PI / 180)).toFloat())
            for (i in 0 until 18) drawLine(s.idle, ray(i * 20.0, 31f), ray(i * 20.0, 34f), 1.5f * u)
            drawCircle(s.well, 28 * u, c, style = Stroke(2 * u))
            val a = 135.0 + 270 * turn
            drawLine(s.text, ray(a, 10f), ray(a, 25f), 5 * u, StrokeCap.Round)
        }
        Txt(value, body(13, s.text, FontWeight.SemiBold))
    }
}

/** One slider of the equalizer. Drag the cap; tap above or below it for a small step. */
@Composable
fun Fader(name: String, shown: String, value: Float, range: Float, step: Float, onChange: (Float) -> Unit, modifier: Modifier = Modifier, tint: Color = LocalSkin.current.warm) {
    val s = LocalSkin.current
    val now by rememberUpdatedState(value)
    val change by rememberUpdatedState(onChange)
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
            Modifier.weight(1f).fillMaxWidth().pointerInput(range) {
                awaitEachGesture {
                    val d = awaitFirstDown()
                    val travel = size.height - 24.dp.toPx()
                    val capAt = 12.dp.toPx() + travel * (0.5f - now / (2 * range))
                    val onCap = kotlin.math.abs(d.position.y - capAt) < 26.dp.toPx()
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
            val top = 12.dp.toPx()
            val travel = size.height - 2 * top
            val x = size.width / 2
            for (i in 0..4) drawLine(s.edge, Offset(x - 9.dp.toPx(), top + travel * i / 4), Offset(x + 9.dp.toPx(), top + travel * i / 4), 1.dp.toPx())
            val r = 3.dp.toPx()
            drawRoundRect(s.well, Offset(x - r, top - r), Size(2 * r, travel + 2 * r), CornerRadius(r))
            drawRoundRect(s.edge, Offset(x - r, top - r), Size(2 * r, travel + 2 * r), CornerRadius(r), Stroke(1.dp.toPx()))
            val y = top + travel * (0.5f - value / (2 * range))
            val mid = top + travel / 2
            drawLine(tint, Offset(x, mid), Offset(x, y), 4.dp.toPx())
            val w = minOf(30.dp.toPx(), size.width - 3.dp.toPx())
            val h = 24.dp.toPx()
            drawRoundRect(s.idle, Offset(x - w / 2, y - h / 2), Size(w, h), CornerRadius(5.dp.toPx()))
            drawRoundRect(s.soft, Offset(x - w / 2, y - h / 2), Size(w, h), CornerRadius(5.dp.toPx()), Stroke(1.dp.toPx()))
            drawLine(tint, Offset(x - w / 2, y), Offset(x + w / 2, y), 3.dp.toPx())
        }
        Txt(name, body(13, s.soft))
    }
}

/** A sideways slider. from is where the colored part starts (0 to 1). */
@Composable
fun Slide(label: String, value: Float, onChange: (Float) -> Unit, modifier: Modifier = Modifier, from: Float = 0f, tint: Color = LocalSkin.current.accent) {
    val s = LocalSkin.current
    val change by rememberUpdatedState(onChange)
    Canvas(
        modifier.height(48.dp).semantics {
            contentDescription = label
            progressBarRangeInfo = androidx.compose.ui.semantics.ProgressBarRangeInfo(value, 0f..1f)
            setProgress { change(it.coerceIn(0f, 1f)); true }
        }.pointerInput(Unit) {
            awaitEachGesture {
                val d = awaitFirstDown()
                val pad = 9.dp.toPx()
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
        val pad = 9.dp.toPx()
        val y = size.height / 2
        val run = size.width - 2 * pad
        drawLine(s.edge, Offset(pad, y), Offset(pad + run, y), 5.dp.toPx(), StrokeCap.Round)
        drawLine(s.well, Offset(pad, y), Offset(pad + run, y), 3.dp.toPx(), StrokeCap.Round)
        drawLine(tint, Offset(pad + run * from, y), Offset(pad + run * value, y), 4.dp.toPx())
        val w = 18.dp.toPx()
        val h = 26.dp.toPx()
        drawRoundRect(s.idle, Offset(pad + run * value - w / 2, y - h / 2), Size(w, h), CornerRadius(5.dp.toPx()))
        drawRoundRect(s.soft, Offset(pad + run * value - w / 2, y - h / 2), Size(w, h), CornerRadius(5.dp.toPx()), Stroke(1.dp.toPx()))
    }
}

enum class Tab(val title: String) { Library("Library"), Eq("EQ"), Search("Search"), Menu("Menu") }

@Composable
fun BottomBar(current: Tab?, onTab: (Tab) -> Unit, modifier: Modifier = Modifier) {
    val s = LocalSkin.current
    Column(modifier.fillMaxWidth().background(s.bar)) {
        Box(Modifier.fillMaxWidth().height(1.dp).background(s.line))
        Row(Modifier.fillMaxWidth().height(60.dp).padding(horizontal = 10.dp)) {
            Tab.entries.forEach { t ->
                Cell({ onTab(t) }) { Txt(t.title, body(14, if (t == current) (if (t == Tab.Eq) s.warm else s.accent) else s.text, FontWeight.SemiBold)) }
            }
        }
    }
}

@Composable
fun RowScope.Cell(onClick: () -> Unit, content: @Composable () -> Unit) =
    Box(Modifier.weight(1f).fillMaxHeight().clip(RoundedCornerShape(10.dp)).clickable(role = Role.Button, onClick = onClick), Alignment.Center) { content() }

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
