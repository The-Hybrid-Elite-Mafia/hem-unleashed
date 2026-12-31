// HEM Unleashed. Copyright (C) 2026 Hybrid Elite Mafia. GPL-3.0-or-later.
package com.hybridelitemafia.unleashed.equalizer.ui

import android.graphics.BitmapFactory
import android.view.SurfaceHolder
import android.view.SurfaceView
import androidx.activity.compose.BackHandler
import androidx.compose.foundation.*
import androidx.compose.foundation.interaction.MutableInteractionSource
import androidx.compose.foundation.layout.*
import androidx.compose.foundation.lazy.*
import androidx.compose.foundation.lazy.grid.*
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.runtime.*
import androidx.compose.runtime.saveable.rememberSaveable
import androidx.compose.ui.*
import androidx.compose.ui.draw.clip
import androidx.compose.ui.graphics.*
import androidx.compose.ui.layout.ContentScale
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.semantics.*
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.unit.*
import androidx.compose.ui.viewinterop.AndroidView
import com.hybridelitemafia.unleashed.equalizer.*
import kotlinx.coroutines.*
import kotlin.math.roundToInt

/** What the picture and its buttons need. */
class Show(val stage: Stage, val liked: Set<String>, val hears: Boolean, val full: (Boolean) -> Unit, val like: () -> Unit, val nope: () -> Unit, val letHear: () -> Unit, val bringBack: () -> Unit, val groove: Int, val setGroove: (Int) -> Unit, val shine: Int, val setShine: (Int) -> Unit)
val LocalShow = compositionLocalOf<Show?> { null }

/** Where the visuals are drawn. The drawing itself is on its own thread; this only hands over the surface. */
@Composable
private fun Picture(stage: Stage, full: Boolean, modifier: Modifier) = AndroidView({ c ->
    SurfaceView(c).apply {
        holder.addCallback(object : SurfaceHolder.Callback2 {
            override fun surfaceCreated(h: SurfaceHolder) {}
            override fun surfaceChanged(h: SurfaceHolder, format: Int, width: Int, height: Int) = stage.attach(h.surface, width, height, full)
            override fun surfaceDestroyed(h: SurfaceHolder) = stage.detach(h.surface)
            override fun surfaceRedrawNeeded(h: SurfaceHolder) {}
            override fun surfaceRedrawNeededAsync(h: SurfaceHolder, done: Runnable) = stage.whenDrawn(done)
        })
    }
}, modifier)

/** Said instead of a picture while there is none. */
@Composable
private fun BoxScope.Said(show: Show) {
    if (show.stage.empty) Column(Modifier.align(Alignment.Center).padding(16.dp), Arrangement.spacedBy(10.dp), Alignment.CenterHorizontally) {
        Txt("You kicked out every visual.", body(15, DarkSkin.text, FontWeight.SemiBold).merge(centered), lines = 2)
        Push("Bring them all back", show.bringBack, look = Look.Filled)
    } else if (show.stage.waiting) Txt("Getting the first one ready", body(14, DarkSkin.soft).merge(centered), Modifier.align(Alignment.Center))
}

@Composable
private fun Votes(show: Show, hole: Int) {
    val now = show.stage.playing
    RoundKey(Icons.dislike, "Nope, kick this one out", show.nope, hole = hole)
    RoundKey(Icons.next, "Next visual", show.stage::next, hole = hole)
    RoundKey(Icons.like, "Like this one", show.like, hole = hole, lit = now != null && now.id in show.liked)
}

/** One slider for the visuals, in percent. tall: the words above it. live = false: the visual that plays now does not have this. */
@Composable
private fun PercentSlide(name: String, short: String, detail: String, percent: Int, most: Int, set: (Int) -> Unit, color: Color, tall: Boolean, live: Boolean = true) {
    val slide: @Composable (Modifier) -> Unit = { Slide(name, percent / most.toFloat(), { v -> set((v * most / 5).roundToInt() * 5) }, it, live = live) }
    val seen = if (live) color else color.copy(alpha = .4f)
    val number: @Composable (Int) -> Unit = { Txt("$percent%", body(it, seen, FontWeight.SemiBold).copy(textAlign = androidx.compose.ui.text.style.TextAlign.End), Modifier.width(48.dp)) }
    if (tall) Column(Modifier.fillMaxWidth().ruled().padding(start = 12.dp, end = 12.dp, top = 12.dp, bottom = 4.dp)) {
        Row(verticalAlignment = Alignment.CenterVertically) { Txt(name, body(16, seen, FontWeight.Medium), Modifier.weight(1f)); number(16) }
        Txt(detail, body(13, LocalSkin.current.soft), lines = 2)
        slide(Modifier.fillMaxWidth())
    } else Row(Modifier.fillMaxWidth(), Arrangement.spacedBy(6.dp), Alignment.CenterVertically) { Txt(short, body(13, seen, FontWeight.Medium), Modifier.width(92.dp), 2); slide(Modifier.weight(1f).height(40.dp)); number(13) }
}
/** How much the music pulses, swirls and spins the picture. */
@Composable
fun GrooveSlide(percent: Int, set: (Int) -> Unit, color: Color, tall: Boolean = false) =
    PercentSlide("Groove: pulse, swirl, spin", "Groove: pulse,\nswirl, spin", "Bass pulses the picture, voices swirl it, drums and guitar push the spin", percent, 200, set, color, tall)
/** How much the flat looks shine like 3D. */
@Composable
fun ShineSlide(percent: Int, set: (Int) -> Unit, color: Color, tall: Boolean = false, live: Boolean = true) =
    PercentSlide("3D shine", "3D shine", "Raised edges, a moving light and glow. The real 3D ones and a few others do not use it.", percent, 100, set, color, tall, live)
/** Both, for beside the picture. */
@Composable
private fun PictureSlides(show: Show, color: Color, modifier: Modifier, touched: () -> Unit = {}) = Column(modifier) {
    GrooveSlide(show.groove, { touched(); show.setGroove(it) }, color)
    ShineSlide(show.shine, { touched(); show.setShine(it) }, color, live = show.stage.playing?.shines != false)
}

/** The visuals in the window where the curve is, with their buttons under them. */
@Composable
fun VisualsWindow(show: Show, height: Dp) = Column(Modifier.fillMaxWidth()) {
    var sliders by rememberSaveable { mutableStateOf(false) }
    Glass(Modifier.fillMaxWidth().height(height), LocalArmor.current.rimScreen, 40) {
        Picture(show.stage, false, Modifier.fillMaxSize())
        Box(Modifier.fillMaxSize().clickable(remember { MutableInteractionSource() }, null, onClickLabel = "Full screen") { show.full(true) }.semantics { contentDescription = "Visuals" }) { Said(show) }
    }
    Row(Modifier.fillMaxWidth().padding(start = 6.u, end = 6.u, top = 6.u), Arrangement.spacedBy(10.u), Alignment.CenterVertically) {
        // The sliders are only there when asked for, so the ones of the equalizer keep their room.
        if (sliders) {
            PictureSlides(show, DarkSkin.soft, Modifier.padding(start = 14.u).weight(1f))
            RoundKey(Icons.groove, "Groove and shine", { sliders = false }, lit = true)
            return@Row
        }
        Votes(show, 103)
        Txt(show.stage.playing?.name.orEmpty(), body(13, DarkSkin.soft, FontWeight.Medium).merge(centered), Modifier.weight(1f).semantics { contentDescription = "Name of the visual" }, 2)
        RoundKey(Icons.groove, "Groove and shine", { sliders = true })
        RoundKey(Icons.full, "Full screen", { show.full(true) })
    }
    if (!show.hears) Row(Modifier.fillMaxWidth().padding(start = 20.u, end = 6.u, top = 6.u), verticalAlignment = Alignment.CenterVertically) {
        Txt("Not moving with the music yet.", body(13, DarkSkin.soft), Modifier.weight(1f), 2)
        Push("Let them hear it", show.letHear, look = Look.Filled, size = 13)
    }
}

/** The whole phone, edge to edge. The buttons go away by themselves; the first tap brings them back, the next one leaves. */
@Composable
fun VisualsFull(show: Show, covered: Boolean, out: () -> Unit) {
    var touched by remember { mutableIntStateOf(0) }
    var over by remember { mutableStateOf(true) }
    LaunchedEffect(touched, covered) { over = true; if (!covered) { delay(3000); over = false } }
    BackHandler(onBack = out)
    Box(Modifier.fillMaxSize().background(Color.Black)) {
        Picture(show.stage, true, Modifier.fillMaxSize())
        Box(Modifier.fillMaxSize().clickable(remember { MutableInteractionSource() }, null, onClickLabel = if (over) "Leave full screen" else "Show the buttons") { if (over) out() else touched++ }.semantics { contentDescription = "Visuals, full screen" }) {
            Said(show)
        }
        if (over) {
            val dark = Color.Black.copy(alpha = .55f)
            Column(Modifier.align(Alignment.BottomCenter).fillMaxWidth().background(Brush.verticalGradient(listOf(Color.Transparent, dark, dark))).windowInsetsPadding(WindowInsets.displayCutout).padding(start = 16.dp, end = 16.dp, top = 30.dp, bottom = 26.dp), horizontalAlignment = Alignment.CenterHorizontally) {
                Txt(show.stage.playing?.name.orEmpty(), body(15, DarkSkin.text, FontWeight.SemiBold).copy(shadow = Shadow(Color.Black, blurRadius = 6f)))
                if (!show.hears) Row(Modifier.padding(top = 8.dp), Arrangement.spacedBy(10.dp), Alignment.CenterVertically) {
                    Txt("Not moving with the music yet.", body(13, DarkSkin.text))
                    Push("Let them hear it", { touched++; show.letHear() }, look = Look.Filled, size = 13)
                }
                PictureSlides(show, DarkSkin.text, Modifier.padding(top = 4.dp).widthIn(max = 460.dp).fillMaxWidth()) { touched++ }
                Row(Modifier.padding(top = 4.dp), Arrangement.spacedBy(22.u), Alignment.CenterVertically) {
                    val again = { f: () -> Unit -> { touched++; f() } }
                    val x = Show(show.stage, show.liked, show.hears, show.full, again(show.like), again(show.nope), show.letHear, show.bringBack, show.groove, show.setGroove, show.shine, show.setShine)
                    RoundKey(Icons.dislike, "Nope, kick this one out", x.nope, hole = 162)
                    RoundKey(Icons.next, "Next visual", again(show.stage::next), hole = 162)
                    RoundKey(Icons.like, "Like this one", x.like, hole = 162, lit = show.stage.playing?.id.let { it != null && it in show.liked })
                    RoundKey(Icons.unfull, "Leave full screen", out, hole = 162)
                }
            }
        }
    }
}

private val thumbs = HashMap<String, ImageBitmap>()
@Composable
private fun Thumb(look: LookInfo, modifier: Modifier) {
    val c = LocalContext.current
    val b by produceState(thumbs[look.id], look.id) { if (value == null) value = withContext(Dispatchers.IO) { c.assets.open("visuals/thumbs/${look.id}.jpg").use { BitmapFactory.decodeStream(it) }.asImageBitmap() }.also { thumbs[look.id] = it } }
    Box(modifier.clip(RoundedCornerShape(8.dp)).background(DarkSkin.line)) { b?.let { Image(it, null, Modifier.fillMaxSize(), contentScale = ContentScale.Crop) } }
}

/** All the looks, to start any of them. */
@Composable
fun Wall(modifier: Modifier, start: (LookInfo) -> Unit) {
    val looks = Visuals.looks(LocalContext.current)
    LazyVerticalGrid(GridCells.Adaptive(96.dp), modifier, contentPadding = PaddingValues(10.dp), verticalArrangement = Arrangement.spacedBy(10.dp), horizontalArrangement = Arrangement.spacedBy(10.dp)) {
        items(looks, { it.id }) { l ->
            Column(Modifier.clickable(role = androidx.compose.ui.semantics.Role.Button) { start(l) }) {
                Thumb(l, Modifier.fillMaxWidth().aspectRatio(1f))
                Txt(l.name, body(12, LocalSkin.current.text, FontWeight.Medium).merge(centered), Modifier.fillMaxWidth().padding(top = 4.dp))
            }
        }
    }
}

/** Liked or kicked-out ones. */
@Composable
fun Voted(modifier: Modifier, ids: Set<String>, none: String, top: @Composable () -> Unit = {}, tap: (Version) -> Unit) {
    val all = Visuals.versions(LocalContext.current).filter { it.id in ids }
    LazyColumn(modifier) {
        if (all.isEmpty()) item { Txt(none, body(15, LocalSkin.current.text, line = 21.sp), Modifier.padding(20.dp), 6) } else item { top() }
        items(all, { it.id }) { v ->
            Row(Modifier.fillMaxWidth().ruled().clickable(role = androidx.compose.ui.semantics.Role.Button) { tap(v) }.padding(horizontal = 12.dp, vertical = 6.dp), verticalAlignment = Alignment.CenterVertically) {
                Thumb(v.look, Modifier.size(52.dp))
                Txt(v.name, body(16, LocalSkin.current.text, FontWeight.Medium), Modifier.padding(start = 14.dp).weight(1f))
                Icon(Icons.more, LocalSkin.current.soft, 18.dp, Modifier.padding(end = 6.dp))
            }
        }
    }
}
