// HEM Unleashed. Copyright (C) 2026 Hybrid Elite Mafia. GPL-3.0-or-later.
package com.hybridelitemafia.unleashed.player.ui

import android.graphics.SurfaceTexture
import android.view.Surface
import android.view.SurfaceHolder
import android.view.SurfaceView
import android.view.TextureView
import androidx.activity.compose.BackHandler
import androidx.compose.foundation.*
import androidx.compose.foundation.interaction.MutableInteractionSource
import androidx.compose.foundation.layout.*
import androidx.compose.runtime.*
import androidx.compose.ui.*
import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.graphics.*
import androidx.compose.ui.semantics.*
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.unit.*
import androidx.compose.ui.viewinterop.AndroidView
import androidx.lifecycle.Lifecycle
import androidx.lifecycle.LifecycleEventObserver
import androidx.lifecycle.compose.LocalLifecycleOwner
import kotlinx.coroutines.delay

/** What the screens need to know about the visuals. `left`: how many can still play. */
@Immutable
data class VisualView(val on: Boolean = false, val id: String = "", val name: String = "", val liked: Boolean = false, val left: Int = 1, val shown: Boolean = false)

interface VisualActions {
    fun next() {}
    fun nope() {}
    fun like() {}
    fun full(on: Boolean) {}
    fun bringBack() {}
    /** A place to draw on, or no more of it. */
    fun surface(s: Surface, on: Boolean) {}
}

/** The moving picture itself. Drawn by the visuals' own thread, so nothing here runs for each picture. */
@Composable
fun VisualSurface(act: VisualActions, full: Boolean, modifier: Modifier = Modifier) {
    val live = LocalLifecycleOwner.current
    // Only while the app is on the screen: some phones keep the place alive behind other apps.
    val place = remember(act, full) { object {
        var s: Surface? = null; var seen = false
        fun set(n: Surface?) { val o = s; if (o != null && seen) act.surface(o, false); s = n; if (n != null && seen) act.surface(n, true) }
        fun see(on: Boolean) { if (on == seen) return; seen = on; s?.let { act.surface(it, on) } }
    } }
    DisposableEffect(live, place) {
        val o = LifecycleEventObserver { _, e -> if (e == Lifecycle.Event.ON_START) place.see(true) else if (e == Lifecycle.Event.ON_STOP) place.see(false) }
        live.lifecycle.addObserver(o)
        onDispose { live.lifecycle.removeObserver(o); place.see(false) }
    }
    // In the window it has round corners and metal around it. Full screen goes the straight way to the glass, which is quicker.
    if (full) AndroidView({ c -> SurfaceView(c).apply { holder.addCallback(object : SurfaceHolder.Callback {
        override fun surfaceCreated(h: SurfaceHolder) = place.set(h.surface)
        override fun surfaceChanged(h: SurfaceHolder, format: Int, w: Int, height: Int) {}
        override fun surfaceDestroyed(h: SurfaceHolder) = place.set(null)
    }) } }, modifier)
    else AndroidView({ c -> TextureView(c).apply { surfaceTextureListener = object : TextureView.SurfaceTextureListener {
        override fun onSurfaceTextureAvailable(t: SurfaceTexture, w: Int, h: Int) = place.set(Surface(t))
        override fun onSurfaceTextureSizeChanged(t: SurfaceTexture, w: Int, h: Int) {}
        override fun onSurfaceTextureDestroyed(t: SurfaceTexture): Boolean { val o = place.s; place.set(null); o?.release(); return true }
        override fun onSurfaceTextureUpdated(t: SurfaceTexture) {}
    } } }, modifier)
}

private val OnPicture = Shadow(Color.Black, Offset(0f, 2f), 8f)

/** The visuals in a window of a screen: a tap makes them fill the phone. */
@Composable
fun VisualWindow(v: VisualView, act: VisualActions, modifier: Modifier = Modifier, picture: @Composable (Modifier) -> Unit = { VisualSurface(act, false, it) }) = Box(modifier) {
    picture(Modifier.fillMaxSize())
    Box(Modifier.fillMaxSize().clickable(remember { MutableInteractionSource() }, null, onClickLabel = "Full screen") { act.full(true) }.semantics { contentDescription = "Visuals" })
    if (v.left == 0) Empty(act)
    else if (v.name.isNotEmpty()) Txt(v.name, body(12, Color.White, FontWeight.SemiBold).copy(shadow = OnPicture), Modifier.align(Alignment.BottomStart).padding(horizontal = 40.u, vertical = 26.u))
}

@Composable
private fun BoxScope.Empty(act: VisualActions) = Column(Modifier.align(Alignment.Center).padding(20.dp), Arrangement.spacedBy(10.dp), Alignment.CenterHorizontally) {
    Txt("You kicked out every one of them", body(15, Color.White, FontWeight.SemiBold).merge(centered).copy(shadow = OnPicture), lines = 2)
    Push("Bring them all back", act::bringBack, look = Look.Filled)
}

/** Nope, Next, Like, and the size. */
@Composable
fun VisualKeys(v: VisualView, act: VisualActions, full: Boolean, modifier: Modifier = Modifier) = Row(modifier.fillMaxWidth(), Arrangement.spacedBy(10.u), Alignment.CenterVertically) {
    val m = Modifier.weight(1f).height(maxOf(150.u, 48.dp))
    Push("Nope", act::nope, m, tint = DarkSkin.warm, icon = Icons.dislike)
    Push("Next", act::next, m, icon = Icons.next)
    Push("Like", act::like, m.semantics { stateDescription = if (v.liked) "Liked" else "Not liked" }, if (v.liked) Look.Chosen else Look.Plain, icon = Icons.like)
    RoundKey(if (full) Icons.small else Icons.full, if (full) "Back to the window" else "Full screen", { act.full(!full) }, lit = true)
}

/** The whole phone, edge to edge. The buttons lie over the picture and hide by themselves. */
@Composable
fun BoxScope.VisualFull(v: VisualView, act: VisualActions, picture: @Composable (Modifier) -> Unit = { VisualSurface(act, true, it) }) {
    var keys by remember { mutableStateOf(true) }
    var touched by remember { mutableIntStateOf(0) }
    val again = remember(act) { object : VisualActions by act { // using a button keeps them all for a while
        override fun next() { touched++; act.next() }
        override fun nope() { touched++; act.nope() }
        override fun like() { touched++; act.like() }
    } }
    LaunchedEffect(keys, touched, v.left == 0) { if (keys && v.left > 0) { delay(3000); keys = false } }
    BackHandler { act.full(false) }
    picture(Modifier.fillMaxSize())
    Box(Modifier.fillMaxSize().clickable(remember { MutableInteractionSource() }, null, onClickLabel = if (keys) "Back to the window" else "Show the buttons") { if (keys) act.full(false) else keys = true }.semantics { contentDescription = "Visuals, full screen" })
    if (v.left == 0) Empty(again)
    if (keys) Column(Modifier.align(Alignment.BottomCenter).windowInsetsPadding(WindowInsets.displayCutout).padding(horizontal = 16.dp, vertical = 28.dp).widthIn(max = 460.dp)) {
        if (v.left > 0) Txt(v.name, body(14, Color.White, FontWeight.SemiBold).copy(shadow = OnPicture), Modifier.padding(start = 10.dp, bottom = 8.dp))
        VisualKeys(v, again, true)
    }
}
