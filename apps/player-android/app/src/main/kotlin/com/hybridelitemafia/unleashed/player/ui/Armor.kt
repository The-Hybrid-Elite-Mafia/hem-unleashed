// HEM Unleashed. Copyright (C) 2026 Hybrid Elite Mafia. GPL-3.0-or-later.
package com.hybridelitemafia.unleashed.player.ui

import android.content.res.Resources
import android.graphics.Bitmap
import android.graphics.BitmapFactory
import androidx.compose.animation.core.animateFloatAsState
import androidx.compose.animation.core.tween
import androidx.compose.foundation.Canvas
import androidx.compose.foundation.background
import androidx.compose.foundation.layout.*
import androidx.compose.runtime.*
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.draw.drawBehind
import androidx.compose.ui.graphics.CompositingStrategy
import androidx.compose.ui.graphics.graphicsLayer
import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.geometry.Rect
import androidx.compose.ui.geometry.Size
import androidx.compose.ui.graphics.*
import androidx.compose.ui.graphics.drawscope.DrawScope
import androidx.compose.ui.layout.onSizeChanged
import androidx.compose.ui.platform.LocalConfiguration
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.platform.LocalDensity
import androidx.compose.ui.platform.LocalLayoutDirection
import androidx.compose.ui.unit.*
import androidx.compose.foundation.shape.RoundedCornerShape
import com.hybridelitemafia.unleashed.player.R
import android.os.Process
import android.os.SystemClock
import android.util.Log
import java.util.concurrent.Callable
import java.util.concurrent.Future
import java.util.concurrent.LinkedBlockingQueue
import java.util.concurrent.ThreadPoolExecutor
import java.util.concurrent.TimeUnit
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.delay
import kotlinx.coroutines.withContext
import kotlin.math.max
import kotlin.math.min
import kotlin.math.roundToInt

/*
 The owner's armor: metal frame, buttons, knobs, sliders and switches. The pictures are made by tools/armor.py.
 Everything here counts in "units": the art is 1440 units wide, and LocalArmor says how many pixels one unit is.
*/

/** A picture of one part. `k`: its pixels for each pixel of the original artwork. */
class Part(first: Bitmap, val k: Float) {
    /** Changes once, to a copy in the graphics chip's own memory. Whatever draws it then draws again by itself. */
    var image by mutableStateOf(first.asImageBitmap()); private set
    fun toChip() { image = Armor.keep(image) }
}

/** Metal around a hole. The corners never stretch, only the straight stretches between them do. */
class Rim(val part: Part, val cornerX: Float, val cornerY: Float, val margin: Float)

/** Threads for reading the pictures. They end by themselves when there is nothing left to read. */
private val Readers = ThreadPoolExecutor(6, 6, 2, TimeUnit.SECONDS, LinkedBlockingQueue()).apply { allowCoreThreadTimeOut(true) }

class Armor(val unit: Float, private val read: (Int, Float) -> Part) {
    // The parts are read side by side, on as many cores as there are.
    private val waiting = ArrayList<Lazy<*>>()
    private fun <T> later(f: () -> T): Lazy<T> { val job = Readers.submit(Callable { f() }); return lazy { job.get() }.also { waiting += it } }
    private fun load(id: Int, k: Float) = later { read(id, k) }
    private fun rim(id: Int, x: Float, y: Float, m: Float) = later { Rim(read(id, 1f), x, y, m) }
    val button by load(R.drawable.armor_button, .55f); val buttonCyan by load(R.drawable.armor_button_lit_cyan, .55f); val buttonOrange by load(R.drawable.armor_button_lit_orange, .55f)
    val round by load(R.drawable.armor_round, .58f); val roundCyan by load(R.drawable.armor_round_lit_cyan, .58f); val roundOrange by load(R.drawable.armor_round_lit_orange, .58f)
    val knob by load(R.drawable.armor_knob_body, .67f); val knobCyan by load(R.drawable.armor_knob_line_cyan, .67f); val knobOrange by load(R.drawable.armor_knob_line_orange, .67f)
    val capCyan by load(R.drawable.armor_slider_cap_cyan, .54f); val capOrange by load(R.drawable.armor_slider_cap_orange, .54f)
    val wideCyan by load(R.drawable.armor_slider_cap_wide_cyan, .42f); val wideOrange by load(R.drawable.armor_slider_cap_wide_orange, .42f)
    val switchOn by load(R.drawable.armor_switch_on, .74f); val switchOff by load(R.drawable.armor_switch_off, .74f)
    val rimButton by rim(R.drawable.armor_rim_button, 62f, 62f, 22f); val rimWindow by rim(R.drawable.armor_rim_window, 90f, 90f, 22f); val rimScreen by rim(R.drawable.armor_rim_screen, 70f, 70f, 16f)
    val rimSlot by rim(R.drawable.armor_rim_slot, 46f, 60f, 18f); val rimSlotWide by rim(R.drawable.armor_rim_slot_wide, 60f, 40f, 18f)
    val rimSquare by rim(R.drawable.armor_rim_square, 62f, 62f, 22f); val rimSwitch by rim(R.drawable.armor_rim_switch, 69f, 69f, 22f)
    val rimRound by rim(R.drawable.armor_rim_round, 0f, 0f, 22f); val rimRoundSmall by rim(R.drawable.armor_rim_round_small, 0f, 0f, 18f)
    val panel by load(R.drawable.armor_panel, 1f)

    /** The slow part of getting ready, for after the first picture. Not on the drawing thread. */
    fun toChip() { for (x in waiting) when (val v = x.value) { is Part -> v.toChip(); is Rim -> v.part.toChip() } }
    /** Until every part is there. Not on the drawing thread. */
    fun ready() = apply { waiting.forEach { it.value } }

    companion object {
        /** Pictures in the graphics chip's own memory: drawn faster, and not kept twice. Off when drawing without one. */
        var chip = true
        internal fun keep(b: ImageBitmap): ImageBitmap = if (chip) b.asAndroidBitmap().copy(Bitmap.Config.HARDWARE, false)?.asImageBitmap() ?: b else b // the old one may still be on its way to the screen, so it is let go, not thrown out
        /** Reads a part at the size it is shown, never on the drawing thread. `k`: how much smaller than the artwork the stored picture is. */
        fun part(r: Resources, id: Int, k: Float, unit: Float): Part = read(r, id, k, unit).let { (b, size) -> Part(b, size) }
        /** How long this start took until the first picture was drawn. 0: not yet, or the app was already running without a screen. */
        var startedMs = 0L; internal set
        internal var note = "" // where the time of the frame went
        private fun read(r: Resources, id: Int, k: Float, unit: Float): Pair<Bitmap, Float> {
            val o = BitmapFactory.Options()
            val want = min(1f, unit) // the art is stored as a 1440 wide phone shows it
            o.inSampleSize = if (want < .5f) 2 else 1
            o.inScaled = true; o.inDensity = 10_000; o.inTargetDensity = (10_000 * min(1f, want * o.inSampleSize)).roundToInt()
            return BitmapFactory.decodeResource(r, id, o) to k * want
        }
        private var early: Pair<Float, Future<Pair<Bitmap, Float>>>? = null
        /** The frame is the biggest picture. Reading it can start with the app, before the screen has a size, when the guess is right. */
        fun begin(r: Resources) {
            val m = r.displayMetrics; val unit = min(min(m.widthPixels, m.heightPixels).toFloat(), 480 * m.densityDpi / 160f) / 1440
            synchronized(this) { early = unit to Readers.submit(Callable { read(r, R.drawable.armor_frame, 1f, unit) }) }
        }
        /** The frame for this screen, as four pictures around an empty middle. */
        fun frame(r: Resources, f: Fit): FrameArt {
            val begun = synchronized(this) { early.also { early = null } }
            val art = if (begun?.first == f.unit) begun.second.get() else read(r, R.drawable.armor_frame, 1f, f.unit)
            val whole = art.first; val t0 = SystemClock.elapsedRealtime()
            fun cut(x: Int, y: Int, w: Int, h: Int): ImageBitmap {
                val b = Bitmap.createBitmap(max(1, w), max(1, h), Bitmap.Config.ARGB_8888)
                val c = android.graphics.Canvas(b)
                val paint = android.graphics.Paint(android.graphics.Paint.FILTER_BITMAP_FLAG)
                val k = art.second
                for ((sy, dy) in f.rows) for ((sx, dx) in f.columns) {
                    if (dy.second <= y || dy.first >= y + h || dx.second <= x || dx.first >= x + w) continue
                    c.drawBitmap(whole, android.graphics.Rect((sx.first * k).roundToInt(), (sy.first * k).roundToInt(), min(whole.width, (sx.second * k).roundToInt()), min(whole.height, (sy.second * k).roundToInt())),
                        android.graphics.Rect(dx.first - x, dy.first - y, dx.second - x, dy.second - y), paint)
                }
                return b.asImageBitmap()
            }
            val side = f.px(230); val top = f.px(345); val low = f.px(300)
            val middle = f.height - top - low
            return FrameArt(f, cut(0, 0, f.width, top), cut(0, top, side, middle), cut(f.width - side, top, side, middle), cut(0, f.height - low, f.width, low), side, top, middle).also { whole.recycle(); note = "cut ${SystemClock.elapsedRealtime() - t0}" }
        }
    }
}
class FrameArt(val fit: Fit, top: ImageBitmap, left: ImageBitmap, right: ImageBitmap, low: ImageBitmap, val side: Int, val topHeight: Int, val middle: Int) {
    var top by mutableStateOf(top); private set
    var left by mutableStateOf(left); private set
    var right by mutableStateOf(right); private set
    var low by mutableStateOf(low); private set
    fun toChip() { top = Armor.keep(top); left = Armor.keep(left); right = Armor.keep(right); low = Armor.keep(low) }
}

/** How the frame meets a screen: the difference goes into the plain stretches of the rails and bars, never into a corner, a light's end or the badge. */
data class Fit(val width: Int, val height: Int, val unit: Float) {
    fun px(units: Int) = (units * unit).roundToInt()
    private fun spread(full: Int, size: Int, soft: List<Pair<Int, Int>>): List<Pair<Pair<Int, Int>, Pair<Int, Int>>> {
        val loose = soft.sumOf { it.second - it.first }
        val f = max(.02f, (size / unit - (full - loose)) / loose)
        val out = ArrayList<Pair<Pair<Int, Int>, Pair<Int, Int>>>()
        var at = 0; var y = 0f
        fun piece(to: Int, k: Float) { if (to <= at) return; val n = y + (to - at) * k * unit; out += (at to to) to (y.roundToInt() to n.roundToInt()); at = to; y = n }
        for ((a, b) in soft) { piece(a, 1f); piece(b, f) }
        piece(full, 1f)
        return out
    }
    val rows = spread(3120, height, listOf(560 to 810, 1070 to 1595, 1660 to 2450))
    val columns = spread(1440, width, listOf(199 to 206, 1233 to 1238))
}

/** Pixels in one unit, for the parts. */
val LocalUnit = staticCompositionLocalOf { 1f }
val LocalArmor = staticCompositionLocalOf<Armor> { error("no armor here") }
/** The colors behind glass. The metal plate stays dark in every skin. */
val LocalGlass = staticCompositionLocalOf { DarkSkin }
/** True when the screen is wider than high, so things sit side by side. */
val LocalWide = staticCompositionLocalOf { false }

/** Units to dp. */
val Int.u: Dp @Composable get() = with(LocalDensity.current) { (this@u * LocalUnit.current).toDp() }

private class Loaded(val fit: Fit, val parts: Armor, val frame: FrameArt)

/** The frame around the whole app. Everything else is drawn on the plate inside it. */
@Composable
fun ArmorFrame(modifier: Modifier = Modifier, glass: Skin = DarkSkin, now: Boolean = false, cover: (@Composable BoxScope.() -> Unit)? = null, content: @Composable BoxScope.() -> Unit) {
    val density = LocalDensity.current
    val turned = LocalLayoutDirection.current
    val bars = WindowInsets.systemBars.union(WindowInsets.displayCutout)
    val res = LocalContext.current.resources
    BoxWithConstraints(modifier.fillMaxSize().background(Color.Black)) {
        val top = bars.getTop(density); val left = bars.getLeft(density, turned); val right = bars.getRight(density, turned)
        // A thin gesture line may lie on the bottom bar; three real buttons may not.
        val low = bars.getBottom(density).let { if (it > 36 * LocalConfiguration.current.densityDpi / 160f) it else 0 }
        val w = constraints.maxWidth - left - right; val h = constraints.maxHeight - top - low
        if (w <= 0 || h <= 0) return@BoxWithConstraints
        val dp = LocalConfiguration.current.densityDpi / 160f
        val wide = w > h
        val part = min(min(w, h).toFloat(), 480 * dp) / 1440
        val fresh = Fit(w, h, if (wide || w > 480 * dp || h / part < 1900) min(part, h / 2100f) else part)
        // Something over the whole phone hides the bars, which changes the room. The frame waits for its own room to come back.
        val held = remember { arrayOf<Fit?>(null) }
        val fit = if (cover != null) held[0] ?: fresh else fresh.also { held[0] = it }
        val got by produceState(if (now) load(res, fit, part) else null, fit) { value?.let { if (it.fit == fit) return@produceState }; value = withContext(Dispatchers.IO) { load(res, fit, part) } }
        val a = got ?: return@BoxWithConstraints
        if (!now) LaunchedEffect(a) {
            delay(2500) // the app is on the screen and quiet by then
            withContext(Dispatchers.IO) { val t = SystemClock.elapsedRealtime(); a.frame.toChip(); a.parts.toChip(); Log.i("HEM", "start: to the chip later, ${SystemClock.elapsedRealtime() - t} ms") }
        }
        if (cover == null) Canvas(Modifier.fillMaxSize()) {
            if (!drawnOnce) { drawnOnce = true; Armor.startedMs = SystemClock.elapsedRealtime() - Process.getStartElapsedRealtime(); Log.i("HEM", "start: first drawn ${Armor.startedMs} ms after the app") }
            val f = a.frame; val o = Offset(left.toFloat(), top.toFloat())
            drawRect(Plate, o + Offset(f.side.toFloat(), f.topHeight.toFloat()), Size((f.fit.width - 2 * f.side).toFloat(), f.middle.toFloat()))
            drawImage(f.top, o)
            drawImage(f.left, o + Offset(0f, f.topHeight.toFloat()))
            drawImage(f.right, o + Offset((f.fit.width - f.side).toFloat(), f.topHeight.toFloat()))
            drawImage(f.low, o + Offset(0f, (f.topHeight + f.middle).toFloat()))
        }
        CompositionLocalProvider(LocalArmor provides a.parts, LocalUnit provides part, LocalSkin provides DarkSkin, LocalGlass provides glass, LocalWide provides wide) {
            if (cover != null) { Box(Modifier.fillMaxSize(), content = cover); return@CompositionLocalProvider }
            // The keyboard may cover the bottom bar, never what is being typed.
            val keys = WindowInsets.ime.getBottom(density)
            fun d(px: Float) = with(density) { px.toDp() }
            val u = a.fit.unit
            Box(Modifier.fillMaxSize().padding(start = d(left + 147 * u), end = d(right + 147 * u), top = d(top + (if (wide) 262 else 368) * u), bottom = d(max(low + (if (wide) 236 else 270) * u, keys + 12 * u))), content = content)
        }
    }
}
private val Plate = Color(0xFF02070A)
private var drawnOnce = false
private fun load(r: Resources, f: Fit, unit: Float) = Armor(unit) { id, k -> Armor.part(r, id, k, unit) }.let { parts ->
    val from = SystemClock.elapsedRealtime(); val born = Process.getStartElapsedRealtime()
    val frame = Armor.frame(r, f); val framed = SystemClock.elapsedRealtime()
    Loaded(f, parts.ready(), frame).also { Log.i("HEM", "start: art begun ${from - born} ms after the app, frame took ${framed - from} ms (${Armor.note}), all of it ${SystemClock.elapsedRealtime() - from} ms") }
}

// ---- drawing
/** Keeps the finished picture of a part, so a frame only copies it. Drawn again when the part itself changes. Nothing may stick out of its box. */
fun Modifier.kept() = graphicsLayer { compositingStrategy = CompositingStrategy.Offscreen }

fun DrawScope.whole(p: Part, to: Rect, filter: ColorFilter? = null, alpha: Float = 1f) =
    drawImage(p.image, dstOffset = IntOffset(to.left.roundToInt(), to.top.roundToInt()), dstSize = IntSize(to.width.roundToInt(), to.height.roundToInt()), alpha = alpha, colorFilter = filter)

/** Nine pieces: corners at their own size, the rest stretched between them. Corner sizes: in the picture, and on the screen, in pixels. */
fun DrawScope.nine(p: Part, to: Rect, sx: Float, sy: Float, dx: Float, dy: Float, filter: ColorFilter? = null, middle: Boolean = true, sLow: Float = sy, dLow: Float = dy) {
    val iw = p.image.width; val ih = p.image.height
    val shrink = min(1f, min(to.width / (2 * dx), to.height / (dy + dLow)))
    val xs = intArrayOf(0, sx.roundToInt(), iw - sx.roundToInt(), iw); val ys = intArrayOf(0, sy.roundToInt(), ih - sLow.roundToInt(), ih)
    val xd = intArrayOf(to.left.roundToInt(), (to.left + dx * shrink).roundToInt(), (to.right - dx * shrink).roundToInt(), to.right.roundToInt())
    val yd = intArrayOf(to.top.roundToInt(), (to.top + dy * shrink).roundToInt(), (to.bottom - dLow * shrink).roundToInt(), to.bottom.roundToInt())
    for (j in 0..2) for (i in 0..2) {
        if (i == 1 && j == 1 && !middle) continue
        val sw = xs[i + 1] - xs[i]; val sh = ys[j + 1] - ys[j]; val dw = xd[i + 1] - xd[i]; val dh = yd[j + 1] - yd[j]
        if (sw > 0 && sh > 0 && dw > 0 && dh > 0) drawImage(p.image, IntOffset(xs[i], ys[j]), IntSize(sw, sh), IntOffset(xd[i], yd[j]), IntSize(dw, dh), colorFilter = filter)
    }
}
fun DrawScope.rim(r: Rim, to: Rect, unit: Float) {
    if (r.cornerX == 0f) whole(r.part, to)
    else nine(r.part, to, r.cornerX * r.part.k, r.cornerY * r.part.k, r.cornerX * unit, r.cornerY * unit, middle = false)
}
/** What a pressed part looks like: a little darker. */
val Dim: ColorFilter = ColorFilter.lighting(Color(0xFFB4B4B4), Color.Black)

/** A metal button in its rim. */
fun DrawScope.key(a: Armor, p: Part, unit: Float, down: Boolean) {
    val r = a.rimButton
    val m = (r.margin - 4) * unit
    val hole = Rect(m, m, size.width - m, size.height - m).translate(0f, if (down) 4 * unit else 0f)
    val c = min(46 * unit, hole.height * .32f)
    nine(p, hole, 88 * p.k, 88 * p.k, c, c, if (down) Dim else null)
    rim(r, Rect(Offset.Zero, size), unit)
}

/** The light that falls on glass, `e` pixels in from the edge. */
private fun DrawScope.light(e: Float, unit: Float) {
    val w = size.width - 2 * e; val h = size.height - 2 * e
    val p = Path().apply { moveTo(e, e + 30 * unit); lineTo(e + 30 * unit, e); lineTo(e + w * .5f, e); lineTo(e + max(w * .02f, w * .5f - h * .56f), e + h); lineTo(e + 30 * unit, e + h); lineTo(e, e + h - 30 * unit); close() }
    drawPath(p, Brush.verticalGradient(listOf(Color.White.copy(alpha = .085f), Color.White.copy(alpha = .02f)), e, e + h))
}

/** Dark glass in a metal rim. What is inside may scroll; the light on the glass does not. `over`: the light also falls over what is inside, for pictures. */
@Composable
fun Glass(modifier: Modifier = Modifier, rim: Rim = LocalArmor.current.rimWindow, round: Int = 46, over: Boolean = false, content: @Composable BoxScope.() -> Unit) {
    val unit = LocalUnit.current
    val s = LocalGlass.current
    val m = (rim.margin - 4).roundToInt().u
    Box(modifier) {
        CompositionLocalProvider(LocalSkin provides s) {
            Box(Modifier.matchParentSize().padding(m).kept().clip(RoundedCornerShape(round.u)).background(Brush.verticalGradient(listOf(if (s.light) s.panel else Color(0xFF0C1016), s.well))).drawBehind { if (!over) light(4 * unit, unit) })
            Box(Modifier.padding(m).clip(RoundedCornerShape(round.u)), content = content)
        }
        Canvas(Modifier.matchParentSize()) {
            if (over) light(rim.margin * unit, unit)
            rim(rim, Rect(Offset.Zero, size), unit)
        }
    }
}

/** A plate in its own thin rim, with the printed lines in the corners when it is big enough for them. Plain: without the lines, for panels full of numbers. */
@Composable
fun Panel(modifier: Modifier = Modifier, plain: Boolean = false, content: @Composable BoxScope.() -> Unit) {
    val a = LocalArmor.current; val unit = LocalUnit.current
    Box(modifier) {
        Canvas(Modifier.matchParentSize().kept()) {
        val p = a.panel
        if (plain || size.width < 900 * unit || size.height < 360 * unit) { drawRect(Plate, Offset(16 * unit, 16 * unit), Size(size.width - 32 * unit, size.height - 32 * unit)); rim(a.rimScreen, Rect(Offset.Zero, size), unit) }
        else nine(p, Rect(Offset.Zero, size), 365 * p.k, 145 * p.k, 365 * unit, 145 * unit, sLow = 200 * p.k, dLow = 200 * unit)
        }
        content()
    }
}

/** The metal switch. It swings over in a moment. */
@Composable
fun SwitchArt(on: Boolean, modifier: Modifier = Modifier) {
    val a = LocalArmor.current; val unit = LocalUnit.current
    val t by animateFloatAsState(if (on) 1f else 0f, tween(90), label = "switch")
    Canvas(modifier.size(258.u, 186.u).kept()) {
        rim(a.rimSwitch, Rect(0f, size.height - 143 * unit, 255 * unit, size.height - 4 * unit).translate(1 * unit, 0f), unit)
        val k = .723f * unit
        fun at(p: Part, slide: Float, alpha: Float) = whole(p, Rect(Offset(5 * unit + slide * 10 * unit, size.height - 2 * unit - 249 * k), Size(p.image.width / p.k * k, 249 * k)), alpha = alpha)
        // The plate stays whole while the lever changes sides.
        if (t < 1f) at(a.switchOff, 0f, 1f)
        if (t > 0f) at(a.switchOn, 0f, t)
    }
}
