// HEM Unleashed. Copyright (C) 2026 Hybrid Elite Mafia. GPL-3.0-or-later.
package com.hybridelitemafia.unleashed.equalizer.ui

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
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.heightIn
import androidx.compose.foundation.layout.width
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
import androidx.compose.ui.graphics.vector.ImageVector
import androidx.compose.ui.input.pointer.pointerInput
import androidx.compose.ui.layout.ContentScale
import androidx.compose.ui.graphics.graphicsLayer
import androidx.compose.ui.semantics.disabled
import androidx.compose.ui.semantics.Role
import androidx.compose.ui.semantics.contentDescription
import androidx.compose.ui.semantics.progressBarRangeInfo
import androidx.compose.ui.semantics.role
import androidx.compose.ui.semantics.selected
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
fun Push(text: String, onClick: () -> Unit, modifier: Modifier = Modifier, look: Look = Look.Plain, tint: Color = DarkSkin.warm, size: Int = 14) {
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
    ) { BasicText(text, Modifier.offset(y = if (down) 4.u else 0.dp), body(size, color, FontWeight.SemiBold).copy(shadow = Under), maxLines = 1, softWrap = false, autoSize = TextAutoSize.StepBased(7.sp, size.sp, .5.sp)) }
}

/** A round metal button in its rim. `hole` is the size of the hole in units: 103 small, 162 middle, 245 big. */
@Composable
fun RoundKey(icon: ImageVector, label: String, onClick: () -> Unit, modifier: Modifier = Modifier, hole: Int = 103, lit: Boolean = false, tint: Color = DarkSkin.warm, shift: Int = 0) {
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

/** A sideways slider. from is where the colored part starts (0 to 1). live = false: dim, and it does not move. */
@Composable
fun Slide(label: String, value: Float, onChange: (Float) -> Unit, modifier: Modifier = Modifier, from: Float = 0f, tint: Color = DarkSkin.warm, live: Boolean = true) {
    val a = LocalArmor.current; val unit = LocalUnit.current
    val change by rememberUpdatedState(onChange)
    Canvas(
        modifier.height(48.dp).semantics(mergeDescendants = true) { // a control of its own, also inside something that can be tapped
            contentDescription = label
            progressBarRangeInfo = androidx.compose.ui.semantics.ProgressBarRangeInfo(value, 0f..1f)
            if (live) setProgress { change(it.coerceIn(0f, 1f)); true } else disabled()
        }.graphicsLayer { alpha = if (live) 1f else .35f }.pointerInput(live) {
            if (!live) return@pointerInput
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
                row.forEach { t -> Push(t.title, { onTab(t) }, Modifier.weight(1f).height(maxOf(179.u, 48.dp)).semantics { selected = t == current }, if (t == current) Look.Chosen else Look.Plain) }
            }
        }
    }

/** A screen on the plate: its own content and the four places. `beside` is what stands over the places on a sideways screen. */
@Composable
fun Plate(tab: Tab?, onTab: (Tab) -> Unit, beside: @Composable () -> Unit = {}, content: @Composable ColumnScope.() -> Unit) {
    if (LocalWide.current) Row(Modifier.fillMaxSize(), Arrangement.spacedBy(24.u)) {
        Column(Modifier.weight(1f).fillMaxHeight(), content = content)
        Column(Modifier.weight(.46f).fillMaxHeight(), Arrangement.SpaceBetween) { beside(); BottomBar(tab, onTab, square = true) }
    } else Column(Modifier.fillMaxSize()) {
        Column(Modifier.weight(1f).fillMaxWidth(), content = content)
        // While something is being typed, the room belongs to the words.
        if (WindowInsets.ime.getBottom(LocalDensity.current) == 0) { Box(Modifier.height(14.u)); BottomBar(tab, onTab) }
    }
}

fun hz(f: Double): String = when {
    f < 1000 -> "${f.roundToInt()}"
    else -> (f / 1000).let { if (it % 1.0 < 0.05 || it >= 10) "${it.roundToInt()}K" else "%.1fK".format(it) }
}
fun signed(v: Float, digits: Int = 0): String =
    if (kotlin.math.abs(v) < 0.5 * Math.pow(10.0, -digits.toDouble())) "0" else "%+.${digits}f".format(v)
val centered = TextStyle(textAlign = TextAlign.Center)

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

@Composable
fun Modifier.ruled(): Modifier { val c = LocalSkin.current.line; return drawBehind { drawLine(c, Offset(0f, size.height - .5.dp.toPx()), Offset(size.width, size.height - .5.dp.toPx()), 1.dp.toPx()) } }

/** A small round button that shows a choice: lit with a check when it is on. The line around it takes the tap. */
@Composable
fun Pick(on: Boolean, modifier: Modifier = Modifier) {
    val a = LocalArmor.current
    Box(modifier.size(96.u).drawBehind { whole(if (on) a.roundOrange else a.round, Rect(Offset.Zero, size)) }, Alignment.Center) { if (on) Icon(Icons.check, DarkSkin.text, 44.u) }
}
