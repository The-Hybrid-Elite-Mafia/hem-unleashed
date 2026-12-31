// HEM Unleashed. Copyright (C) 2026 Hybrid Elite Mafia. GPL-3.0-or-later.
package com.hybridelitemafia.unleashed.player

import android.content.Context
import android.graphics.*
import android.os.Build
import android.os.PowerManager
import android.provider.Settings
import android.view.Surface
import androidx.compose.foundation.*
import androidx.compose.foundation.layout.*
import androidx.compose.foundation.lazy.LazyColumn
import androidx.compose.foundation.lazy.grid.*
import androidx.compose.foundation.lazy.items
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.runtime.*
import androidx.compose.ui.*
import androidx.compose.ui.draw.clip
import androidx.compose.ui.graphics.asImageBitmap
import androidx.compose.ui.layout.ContentScale
import androidx.compose.ui.semantics.*
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.unit.dp
import androidx.lifecycle.Lifecycle
import androidx.lifecycle.compose.LocalLifecycleOwner
import androidx.lifecycle.repeatOnLifecycle
import com.hybridelitemafia.unleashed.player.ui.*
import java.io.ByteArrayInputStream
import java.io.File
import java.nio.ByteBuffer
import kotlinx.coroutines.delay
import kotlinx.coroutines.launch

/** One show for the whole app: the player's main screen and its equalizer page look at the same one. */
object Visuals : VisualActions {
    // The order of these is the one in bridge.cpp.
    private enum class Ask { Now, Rules, Votes, Next, Vote, Start, Picture, Liked, Out, Looks, BringBack, Retry }
    class Now(u: Unpack) {
        val id = u.s(); val look = u.s(); val name = u.s(); val liked = u.flag(); val waiting = u.flag(); val left = u.i()
        val pictures = u.l(); val scale = u.f(); val perSecond = u.d(); val shake = u.f(); val shine = u.f(); val canShine = u.flag(); val leftOut = u.list { s() to s() }
    }
    class Look(val id: String, val name: String)

    /** Turned on by the button. Stays on while the app runs, also while another page is open. */
    var on by mutableStateOf(false); private set
    var full by mutableStateOf(false); private set
    var now by mutableStateOf<Now?>(null); private set
    /** Goes up when a like or a nope changed. */
    var voted by mutableIntStateOf(0); private set
    private var open by mutableStateOf(false)
    private lateinit var app: Context
    private const val VOTES = "visuals.votes"

    private fun ask(what: Ask, p: Pack.() -> Unit = {}) = Native.ask(Do.Visuals, Pack().i(what.ordinal).apply(p))
    private fun keep(votes: String) { Core.set(VOTES, votes); voted++; look() }
    fun view() = VisualView(on, now?.id ?: "", now?.name ?: "", now?.liked == true, now?.left ?: 1, (now?.pictures ?: 0) > 0)

    private fun ready(c: Context) {
        if (open) return
        app = c.applicationContext
        Native.visualsOpen(app.assets, File(app.filesDir, "visuals").also { it.mkdirs() }.path.toByteArray(), "${BuildConfig.VERSION_NAME} ${app.packageManager.getPackageInfo(app.packageName, 0).lastUpdateTime}".toByteArray())
        ask(Ask.Votes) { i(1).s(Core.get(VOTES)) }
        open = true
    }
    fun look() { if (open) now = Now(ask(Ask.Now)) }

    fun turn(c: Context, to: Boolean) {
        if (to) { ready(c); rules(c); look() }
        on = to
        full = to && Core.num("vis.size") == 1
    }
    override fun full(on: Boolean) { full = on && this.on }
    override fun next() { if (open) { ask(Ask.Next); look() } }
    override fun nope() { now?.id?.takeIf { it.isNotEmpty() }?.let { vote(it, -1) } }
    override fun like() { now?.takeIf { it.id.isNotEmpty() }?.let { vote(it.id, if (it.liked) 0 else 1) } }
    override fun bringBack() = bringBack("")
    override fun surface(s: Surface, on: Boolean) = Native.visualsShow(s, on)
    fun vote(id: String, v: Int) = keep(ask(Ask.Vote) { s(id).i(v) }.s())
    fun bringBack(id: String) = keep(ask(Ask.BringBack) { s(id) }.s())
    fun retry() { ask(Ask.Retry); look() }
    /** A look, or one version of it, now. */
    fun start(c: Context, id: String) { ready(c); ask(Ask.Start) { s(id) }; if (!on) turn(c, true) else full = Core.num("vis.size") == 1; look() }
    fun liked(c: Context): List<Look> { ready(c); return ask(Ask.Liked).list { Look(s(), s()) } }
    fun out(c: Context): List<Look> { ready(c); return ask(Ask.Out).list { Look(s(), s()) } }
    fun looks(c: Context): List<Look> { ready(c); return ask(Ask.Looks).list { Look(s(), s()) } }
    fun leftOut(c: Context): List<Pair<String, String>> { ready(c); look(); return now?.leftOut ?: emptyList() }
    /** Why a setting does nothing right now, or null when it does. */
    fun dead(setting: String): String? = now?.takeIf { on && setting == "vis.shine" && it.id.isNotEmpty() && !it.canShine }?.let { "${it.name} has no shine to turn, so this does nothing on it" }
    /** After a backup came back. */
    fun reread() { if (open) { ask(Ask.Votes) { i(1).s(Core.get(VOTES)) }; voted++; look() } }

    // ---- what it goes by
    private var hot = false
    private var gaps = 0L; private var easyUntil = 0L; private var easy = false
    /** The music comes first: a gap in the sound, whatever made it, and the visuals draw half as much for a minute. */
    private fun mind(c: Context) {
        val t = android.os.SystemClock.elapsedRealtime()
        if (Core.now.gaps > gaps) easyUntil = t + 60_000
        gaps = Core.now.gaps
        if (easy != t < easyUntil) { easy = !easy; rules(c) }
    }
    private fun rules(c: Context) {
        if (!open) return
        val seconds = listOf(5, 10, 20, 30, 0).getOrElse(Core.num("vis.seconds")) { 10 }
        val calm = Settings.Global.getFloat(c.contentResolver, Settings.Global.ANIMATOR_DURATION_SCALE, 1f) == 0f
        ask(Ask.Rules) { i(seconds).i(Core.on("vis.likes")).i(calm).i(hot || easy).i(Core.num("vis.groove")).i(Core.num("vis.shine")) }
    }

    private const val SIDE = 1024
    private fun mine(c: Context) = File(c.filesDir, "visuals-photo.jpg")
    var photo by mutableIntStateOf(0); private set // goes up when the listener's own picture changed
    fun hasPhoto(c: Context) = mine(c).exists()
    /** Any thread. Turned the right way up, and no bigger than needed. */
    fun usePhoto(c: Context, b: ByteArray): Boolean {
        val got: Bitmap? = try {
            if (Build.VERSION.SDK_INT >= 28) ImageDecoder.decodeBitmap(ImageDecoder.createSource(ByteBuffer.wrap(b))) { d, info, _ ->
                d.allocator = ImageDecoder.ALLOCATOR_SOFTWARE
                val k = SIDE / maxOf(info.size.width, info.size.height).toFloat()
                if (k < 1) d.setTargetSize(maxOf(1, (info.size.width * k).toInt()), maxOf(1, (info.size.height * k).toInt()))
            } else {
                val o = BitmapFactory.Options().apply { inJustDecodeBounds = true }
                BitmapFactory.decodeByteArray(b, 0, b.size, o)
                o.inJustDecodeBounds = false; o.inSampleSize = 1
                while (maxOf(o.outWidth, o.outHeight) / o.inSampleSize > SIDE) o.inSampleSize *= 2
                val turn = when (android.media.ExifInterface(ByteArrayInputStream(b)).getAttributeInt(android.media.ExifInterface.TAG_ORIENTATION, 1)) { 3 -> 180f; 6 -> 90f; 8 -> 270f; else -> 0f }
                BitmapFactory.decodeByteArray(b, 0, b.size, o)?.let { p -> if (turn == 0f) p else Bitmap.createBitmap(p, 0, 0, p.width, p.height, Matrix().apply { postRotate(turn) }, true) }
            }
        } catch (_: java.io.IOException) { null }
        if (got == null) return false
        val f = File(c.filesDir, "visuals-photo.new")
        f.outputStream().use { got.compress(Bitmap.CompressFormat.JPEG, 92, it) }
        return f.renameTo(mine(c)).also { photoChanged() }
    }
    fun dropPhoto(c: Context) { mine(c).delete(); photoChanged() }
    private fun photoChanged() { Core.scope.launch { photo++ } }
    /** The listener's own picture, else the cover of this song, else the crowned badge from the app's frame, which only fills the tunnel. */
    @android.annotation.SuppressLint("ResourceType") // a picture is read as a file here, to take a piece of it
    private fun picture(c: Context, song: Long): Pair<Bitmap, Boolean> {
        BitmapFactory.decodeFile(mine(c).path)?.let { return it to true }
        if (song > 0) Core.cover(song.toString(), false)?.let { return it to true }
        val all = c.resources.openRawResource(R.drawable.armor_frame).use { @Suppress("DEPRECATION") BitmapRegionDecoder.newInstance(it, false) }!!
        return try { all.decodeRegion(Rect(585, 0, 855, 330), null) to false } finally { all.recycle() }
    }
    private fun hand(b: Bitmap, real: Boolean) {
        val k = minOf(1f, SIDE / maxOf(b.width, b.height).toFloat())
        val soft = if (k == 1f && b.config == Bitmap.Config.ARGB_8888) b else {
            val o = Bitmap.createBitmap(maxOf(1, (b.width * k).toInt()), maxOf(1, (b.height * k).toInt()), Bitmap.Config.ARGB_8888)
            Canvas(o).drawBitmap(b, null, Rect(0, 0, o.width, o.height), Paint(Paint.FILTER_BITMAP_FLAG)); o
        }
        val raw = ByteBuffer.allocate(soft.width * soft.height * 4).also(soft::copyPixelsToBuffer).array()
        ask(Ask.Picture) { i(soft.width).i(soft.height).i(real).b(raw) }
    }

    /** Runs with the screens, while the visuals are on. */
    @Composable
    fun Keeper(c: Context) {
        val live = LocalLifecycleOwner.current
        if (!open) return
        LaunchedEffect(on) { if (on) live.repeatOnLifecycle(Lifecycle.State.STARTED) { gaps = Core.now.gaps; rules(c); while (true) { look(); mind(c); delay(200) } } }
        LaunchedEffect(Core.opt("vis.seconds"), Core.opt("vis.likes"), Core.opt("vis.groove"), Core.opt("vis.shine")) { rules(c) }
        val song = Core.song?.id ?: 0L
        LaunchedEffect(on, song, photo) { if (on) Core.io { try { val (b, real) = picture(c, song); hand(b, real) } catch (e: java.io.IOException) { android.util.Log.w("HEM", "visuals: no picture", e) } } }
        if (Build.VERSION.SDK_INT >= 29) DisposableEffect(on) {
            val power = c.getSystemService(PowerManager::class.java)
            val heat = PowerManager.OnThermalStatusChangedListener { s -> val h = s >= PowerManager.THERMAL_STATUS_MODERATE; if (h != hot) { hot = h; rules(c) } }
            if (on) power.addThermalStatusListener(c.mainExecutor, heat)
            onDispose { if (on) power.removeThermalStatusListener(heat) }
        }
    }
}

@Composable
private fun thumb(look: String): androidx.compose.ui.graphics.ImageBitmap? {
    val c = androidx.compose.ui.platform.LocalContext.current
    val b by produceState<Bitmap?>(null, look) { value = Core.io { try { c.assets.open("visuals/thumbs/$look.jpg").use(BitmapFactory::decodeStream) } catch (_: java.io.IOException) { null } } }
    return remember(b) { b?.asImageBitmap() }
}

/** The rows on the Visuals page above its settings. */
@Composable
fun VisualRows(x: Screens) {
    val c = x.host; val s = LocalSkin.current
    val v = Visuals.voted; val p = Visuals.photo
    val likes = remember(v) { Visuals.liked(c).size }; val out = remember(v) { Visuals.out(c).size }
    val lame = remember(v) { Visuals.leftOut(c) }
    @Composable fun n(t: String) = Txt(t, body(14, s.accent, FontWeight.SemiBold))
    MenuRow("The wall", "All ${remember { Visuals.looks(c).size }} looks. Tap one to start it") { x.go(Place.Wall) }
    MenuRow("Your likes", "Tap one to play it", { n("$likes") }) { x.go(Place.Voted(true)) }
    MenuRow("Kicked out", "Bring back one, or all of them", { n("$out") }) { x.go(Place.Voted(false)) }
    val own = remember(p) { Visuals.hasPhoto(c) }
    MenuRow("Your picture", "For Photo Star, Photo Storm and Photo Tunnel", { n(if (own) "Yours" else "The cover") }) {
        x.menu("Your picture", "Photo Star, Photo Storm and Photo Tunnel are made of it",
            Choice("Pick a picture") { c.pickPicture { b -> Core.go { Core.message = if (Core.io { Visuals.usePhoto(c, b) }) "Your picture is in" else "That picture could not be read" } } },
            Choice("The cover of the song playing", on = !own) { Visuals.dropPhoto(c) })
    }
    if (lame.isNotEmpty()) MenuRow("Left out by the player", lame.joinToString(", ") { (l, why) -> "${Visuals.looks(c).firstOrNull { it.id == l }?.name ?: l}: ${why.take(80)}" }) {
        x.menu("These do not work on this phone", lame.joinToString(", ") { it.first }, Choice("Try them again") { Visuals.retry(); Core.message = "They are back in" }, Choice("Leave them out") {})
    }
}

/** The page with the picture: the main screen, in the size the listener chose. */
private fun Screens.play(id: String) { Visuals.start(host, id); go(Place.Player) }

@Composable
fun WallPlace(x: Screens, open: () -> Unit) = Page("The wall", { x.back() }, Tab.Menu, playerState(), x.player, open) {
    val all = remember { Visuals.looks(x.host) }
    LazyVerticalGrid(GridCells.Adaptive(104.dp), Modifier.weight(1f), contentPadding = PaddingValues(8.dp), horizontalArrangement = Arrangement.spacedBy(8.dp), verticalArrangement = Arrangement.spacedBy(10.dp)) {
        items(all, key = { it.id }) { l ->
            Column(Modifier.clickable(onClickLabel = "Start it") { x.play(l.id) }) {
                Thumb(l.id, Modifier.fillMaxWidth().aspectRatio(1f))
                Txt(l.name, body(12, LocalSkin.current.text, FontWeight.Medium), Modifier.padding(top = 4.dp))
            }
        }
    }
}
@Composable
private fun Thumb(look: String, modifier: Modifier) {
    val b = thumb(look)
    Box(modifier.clip(RoundedCornerShape(8.dp)).background(LocalSkin.current.well)) { if (b != null) Image(b, null, Modifier.fillMaxSize(), contentScale = ContentScale.Crop) }
}

@Composable
fun VotedPlace(x: Screens, liked: Boolean, open: () -> Unit) = Page(if (liked) "Your likes" else "Kicked out", { x.back() }, Tab.Menu, playerState(), x.player, open) {
    val s = LocalSkin.current
    val all = remember(Visuals.voted) { if (liked) Visuals.liked(x.host) else Visuals.out(x.host) }
    if (all.isEmpty()) Txt(if (liked) "No likes yet. Tap Like under a visual and it lands here." else "Nothing is kicked out.", body(15, s.soft), Modifier.padding(16.dp), 4)
    LazyColumn(Modifier.weight(1f)) {
        if (!liked && all.size > 1) item("all") { MenuRow("Bring them all back") { Visuals.bringBack() } }
        items(all, key = { it.id }) { l ->
            Row(Modifier.fillMaxWidth().clickable(enabled = liked, onClickLabel = "Play it") { x.play(l.id) }.padding(horizontal = 10.dp, vertical = 6.dp), verticalAlignment = Alignment.CenterVertically) {
                Thumb(l.id.substringBeforeLast('-'), Modifier.size(56.dp))
                Txt(l.name, body(15, s.text, FontWeight.Medium), Modifier.weight(1f).padding(horizontal = 12.dp))
                if (liked) IconButton(Icons.like, "Take the like off ${l.name}", s.accent, { Visuals.vote(l.id, 0) })
                else Push("Bring back", { Visuals.bringBack(l.id) })
            }
        }
    }
}
