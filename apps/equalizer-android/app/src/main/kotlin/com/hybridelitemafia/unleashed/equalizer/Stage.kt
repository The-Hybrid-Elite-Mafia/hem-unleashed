// HEM Unleashed. Copyright (C) 2026 Hybrid Elite Mafia. GPL-3.0-or-later.
package com.hybridelitemafia.unleashed.equalizer

import android.content.Context
import android.graphics.*
import android.media.AudioManager
import android.media.audiofx.Visualizer
import android.opengl.*
import android.os.*
import android.provider.Settings
import android.util.Log
import android.view.Choreographer
import android.view.Surface
import androidx.compose.runtime.*
import java.io.File
import java.nio.ByteBuffer
import java.util.concurrent.*
import kotlin.math.max

/** How one look ran on this phone. */
class Ran(val look: String, val fps: Float, val size: Float)

/**
 * Runs the visuals: one thread with its own graphics context that draws, and one that builds shaders ahead of time.
 * The show goes on when the picture moves from the window to the full screen and back; only the surface changes.
 */
class Stage(private val app: Context) : Choreographer.FrameCallback {
    // ---- what the screens show. Changed on the main thread.
    var playing by mutableStateOf<Version?>(null); private set
    /** Nothing to draw yet: the very first look is being built. */
    var waiting by mutableStateOf(true); private set
    /** Every visual was kicked out. */
    var empty by mutableStateOf(false); private set
    /** Look and reason, for looks this phone cannot build or cannot keep up with. */
    var left by mutableStateOf<Map<String, String>>(emptyMap()); private set
    /** For tests: pictures drawn so far, and how loud the visuals hear it, 0 to 1. */
    @Volatile var drawn = 0L; private set
    @Volatile var hears = 0f; private set
    /** For tests: how hard drums, guitar and voice hit, 0 to 1, and how much of it goes into the picture. */
    @Volatile var hit = 0f; private set
    @Volatile var shaking = 1f; private set
    /** For tests: how much of the 3D shine goes into the picture. */
    @Volatile var shining = 1f; private set
    /** The phone may give out what it plays. */
    @Volatile var mayHear = false

    private val main = Handler(Looper.getMainLooper())
    private val thread = HandlerThread("visuals", Process.THREAD_PRIORITY_DISPLAY).apply { start() }
    private val work = Handler(thread.looper)
    private val builder = Executors.newSingleThreadExecutor { r -> Thread({ Process.setThreadPriority(Process.THREAD_PRIORITY_BACKGROUND); r.run() }, "visuals-build").apply { isDaemon = true } }
    private val memory = app.getSharedPreferences("visuals", Context.MODE_PRIVATE)
    private val audio = app.getSystemService(AudioManager::class.java)
    private val power = app.getSystemService(PowerManager::class.java)

    // ---- the drawing thread's own
    private var h = 0L
    private var gl: Gl? = null
    private var surface: Surface? = null
    private var window: EGLSurface = EGL14.EGL_NO_SURFACE
    private var full = false
    private var all: List<Version> = emptyList()
    private var byId: Map<String, Version> = emptyMap()
    private var liked = emptySet<String>(); private var out = emptySet<String>(); private var onlyLiked = false
    private var seconds = 10
    private var shake = 1f; private var shine = 1f  // the sliders
    private var now: Version? = null
    private var asked: Version? = null       // picked by hand
    private var hurry = false                // Next or Nope: as soon as it can
    private var shown = 0.0
    private val loaded = HashSet<String>()   // looks the painter holds
    private val slow = HashSet<String>()     // looks being built by the painter itself, on phones that keep no finished programs
    private val building = ConcurrentHashMap.newKeySet<String>()
    private val broken = LinkedHashMap<String, String>()
    private var kept: File? = null
    private var givesOut = true              // this phone hands out finished programs. Nearly all do
    private var ear: Visualizer? = null
    private var wave = ByteArray(0)
    private var earAgain = 0L
    private var looked = 0L; private var hot = false; private var music = false; private var still = false
    private var last = 0L
    private var frames = 0; private var spent = 0.0
    private var photoOn = false
    private val waitingForPicture = ArrayList<Runnable>()
    private var gone = false
    private var leftOut = emptySet<String>()
    private val hearStore: () -> Unit = { settings(Store.saved) }

    init {
        val saved = Store.saved
        work.post {
            h = Visuals.make()
            all = Visuals.versions(app)
            byId = all.associateBy { it.id }
            liked = saved.liked; out = saved.kicked; onlyLiked = saved.visualsOnlyLiked; seconds = saved.visualsSeconds; shake = saved.visualsShake / 100f; shine = saved.visualsShine / 100f
            memory.getStringSet("tooSlow", emptySet())!!.forEach { broken[it] = SLOW }
            deal(); tellLeft()
        }
        Store.listeners += hearStore
    }

    // ---- orders from the main thread
    fun attach(s: Surface, width: Int, height: Int, isFull: Boolean) { work.post { open(s, width, height, isFull) } }
    /** Waits until the drawing thread has let go of it, as Android wants. */
    fun detach(s: Surface) {
        val done = CountDownLatch(1)
        work.post { if (surface === s) shut(); done.countDown() }
        done.await(3, TimeUnit.SECONDS)
    }
    /** Runs f after the next picture is on the screen, or soon anyway. */
    fun whenDrawn(f: Runnable) { work.post { waitingForPicture += f; work.postDelayed({ if (waitingForPicture.remove(f)) f.run() }, 400) } }
    fun next() { work.post { asked = null; hurry = true } }
    fun play(v: Version) { work.post { asked = v } }
    private fun settings(s: Saved) { work.post {
        seconds = s.visualsSeconds; shake = s.visualsShake / 100f; shine = s.visualsShine / 100f
        if (s.visualsOnlyLiked != onlyLiked) { onlyLiked = s.visualsOnlyLiked; Visuals.onlyLiked(h, onlyLiked) }
        if (s.liked == liked && s.kicked == out) return@post
        // One vote more goes in as a vote, so the round that is under way goes on.
        val more = s.liked - liked; val less = s.kicked - out
        val simple = liked - s.liked - less.toSet() == emptySet<String>() && out - s.kicked - more == emptySet<String>()
        liked = s.liked; out = s.kicked
        if (simple) { more.forEach { Visuals.like(h, it) }; less.forEach { Visuals.nope(h, it) } } else Visuals.votes(h, liked.toTypedArray(), (out + leftOut).toTypedArray())
        if (now?.id in less) { asked = null; hurry = true }
    } }
    fun photoChanged() { work.post { loadPhoto() } }
    /** Give looks that were too slow another chance. */
    fun tryAgain() { work.post { broken.clear(); memory.edit().remove("tooSlow").apply(); deal(); tellLeft() } }
    fun ran(): List<Ran> = Visuals.looks(app).mapNotNull { l -> memory.getFloat("fps.${l.id}", 0f).takeIf { it > 0 }?.let { Ran(l.name, it, memory.getFloat("size.${l.id}.true", memory.getFloat("size.${l.id}.false", l.start))) } }
    fun close() { Store.listeners -= hearStore; work.post { gone = true; shut(); gl?.let { it.current(null); Visuals.painter(h, false); it.close() }; gl = null; Visuals.free(h); h = 0; thread.quitSafely() }; builder.shutdown() }

    // ---- the drawing thread
    private fun deal() {
        // The numbers stay the same, so a version is always known by its place in the full list.
        Visuals.show(h, all.map { it.look.id }.toTypedArray(), IntArray(all.size) { all[it].number }, FloatArray(all.size * 11) { all[it / 11].mix[it % 11] }, arrayOf("photo-star", "photo-storm"), SystemClock.elapsedRealtimeNanos())
        leftOut = all.filter { it.look.id in broken }.map { it.id }.toSet()
        Visuals.votes(h, liked.toTypedArray(), (out + leftOut).toTypedArray())
        Visuals.havePhoto(h, photoOn)
        Visuals.onlyLiked(h, onlyLiked)
    }

    private fun open(s: Surface, width: Int, height: Int, isFull: Boolean) {
        if (gone || !s.isValid) return
        try {
            val g = gl ?: Gl().also { gl = it; begin(it) }
            if (surface !== s) {
                if (window != EGL14.EGL_NO_SURFACE) { g.current(null); g.drop(window) }
                window = EGL14.EGL_NO_SURFACE; surface = null
                window = g.window(s); surface = s
            }
            g.current(window)
            if (full != isFull) { keepScale(); full = isFull; now?.let { startScale(it) } }
            Visuals.screen(h, width, height)
            still = Settings.Global.getFloat(app.contentResolver, Settings.Global.ANIMATOR_DURATION_SCALE, 1f) == 0f
            last = 0; looked = 0
            Choreographer.getInstance().removeFrameCallback(this)
            Choreographer.getInstance().postFrameCallback(this)
        } catch (e: IllegalStateException) { Log.w("HEM", "visuals: ${e.message}"); shut() }
    }

    private fun shut() {
        Choreographer.getInstance().removeFrameCallback(this)
        deaf()
        keepScale()
        gl?.let { it.current(null); if (window != EGL14.EGL_NO_SURFACE) it.drop(window) }
        window = EGL14.EGL_NO_SURFACE; surface = null
        waitingForPicture.toList().also { waitingForPicture.clear() }.forEach { it.run() }
    }

    /** A fresh graphics context: a new painter, and the same look goes on. */
    private fun begin(g: Gl) {
        g.current(null)
        loaded.clear(); slow.clear()
        Visuals.painter(h, true)
        val key = "${app.packageManager.getPackageInfo(app.packageName, 0).lastUpdateTime} ${GLES30.glGetString(GLES30.GL_RENDERER)} ${GLES30.glGetString(GLES30.GL_VERSION)}"
        val folder = File(app.cacheDir, "looks")
        kept = File(folder, Integer.toHexString(key.hashCode())).also { mine -> folder.listFiles()?.forEach { if (it != mine) it.deleteRecursively() }; mine.mkdirs() }
        Log.i("HEM", "visuals: $key")
        loadPhoto()
        now?.let { asked = asked ?: it; now = null }
    }

    private fun lost() {
        Log.w("HEM", "visuals: the graphics context was lost, starting again")
        val s = surface ?: return
        val size = IntArray(2)
        gl?.let { size[0] = it.size(window, EGL14.EGL_WIDTH); size[1] = it.size(window, EGL14.EGL_HEIGHT); it.current(null); it.drop(window); Visuals.painter(h, false); it.close() }
        gl = null; window = EGL14.EGL_NO_SURFACE; surface = null
        if (size[0] > 0) open(s, size[0], size[1], full)
    }

    override fun doFrame(t: Long) {
        if (surface == null || gone) return
        Choreographer.getInstance().postFrameCallback(this)
        // 60 a second, on a faster screen on every second tick; 30 on a hot phone.
        if (last != 0L && t - last < if (hot) 30_000_000L else 14_500_000L) return
        val dt = if (last == 0L) 1 / 60.0 else (t - last) / 1e9
        last = t
        look(t)
        change(dt)
        val v = now ?: return
        listen(t)
        shaking = if (still) shake / 4 else shake; shining = shine
        hears = Visuals.draw(h, v.index, if (ear != null) wave else null, ear?.samplingRate?.div(1000) ?: 48000, dt, if (still) 1 / 3f else 1f, shaking, shining)
        hit = Visuals.hit(h)
        val g = gl ?: return
        if (!g.show(window)) return if (g.contextLost()) lost() else shut()
        drawn++
        if (waitingForPicture.isNotEmpty()) waitingForPicture.toList().also { waitingForPicture.clear() }.forEach { it.run() }
        if (dt < .5) { frames++; spent += dt }
    }

    /** Things that need no look sixty times a second. */
    private fun look(t: Long) {
        if (looked != 0L && t - looked < 500_000_000L) return
        looked = t
        music = audio.isMusicActive
        val warm = power.currentThermalStatus >= PowerManager.THERMAL_STATUS_MODERATE
        if (warm != hot) { hot = warm; now?.let { startScale(it) } }
    }

    /** Is it time for another, and is that one ready? */
    private fun change(dt: Double) {
        shown += dt
        if (asked != null && asked === now) { asked = null; shown = max(shown, .7).coerceAtMost(1.0) }
        if (now != null && shown < .7) return  // let the last change finish first
        val want = asked ?: Visuals.peek(h)?.let { byId.getValue(it) }
        if (want == null) { hurry = false; return tell(null) }
        if (!prepare(want.look.id)) return
        if (now != null && asked == null && !hurry && (seconds == 0 || shown < seconds)) return ahead()
        val byHand = asked != null
        if (!byHand) Visuals.next(h)
        keepScale(); note()
        val bad = Visuals.use(h, want.look.id)
        loaded += want.look.id; slow -= want.look.id
        if (bad.isNotEmpty()) { loaded -= want.look.id; asked = null; return leaveOut(want.look.id, bad) }
        if (still) unmelt(want)
        startScale(want)
        now = want; asked = null; hurry = false; shown = 0.0; frames = 0; spent = 0.0
        tell(want)
        // One that was picked by hand may be the look that is up next: never the same twice in a row.
        if (byHand && Visuals.peek(h)?.let { byId.getValue(it).look.id } == want.look.id) Visuals.next(h)
    }

    /** "Remove animations" is on: the change happens at once. The melting is run off unseen, very small. */
    private fun unmelt(v: Version) {
        val b = IntArray(1); val x = IntArray(1)
        GLES30.glGenTextures(1, x, 0); GLES30.glBindTexture(GLES30.GL_TEXTURE_2D, x[0])
        GLES30.glTexImage2D(GLES30.GL_TEXTURE_2D, 0, GLES30.GL_RGBA8, 48, 48, 0, GLES30.GL_RGBA, GLES30.GL_UNSIGNED_BYTE, null)
        GLES30.glGenFramebuffers(1, b, 0); GLES30.glBindFramebuffer(GLES30.GL_FRAMEBUFFER, b[0])
        GLES30.glFramebufferTexture2D(GLES30.GL_FRAMEBUFFER, GLES30.GL_COLOR_ATTACHMENT0, GLES30.GL_TEXTURE_2D, x[0], 0)
        Visuals.setScale(h, .16f, false)
        repeat(7) { Visuals.draw(h, v.index, null, 48000, .1, 0f, 0f, 0f) }
        GLES30.glBindFramebuffer(GLES30.GL_FRAMEBUFFER, 0)
        GLES30.glDeleteFramebuffers(1, b, 0); GLES30.glDeleteTextures(1, x, 0)
    }

    /** True when the painter can switch to it without a stop. Starts the building when it has to. */
    private fun prepare(look: String): Boolean {
        if (look in loaded) return true
        if (look in slow) return Visuals.ready(h, look)
        if (look in building) return false
        val f = File(kept, look)
        if (f.length() > 4) {
            val bytes = try { f.readBytes() } catch (_: java.io.IOException) { ByteArray(0) }
            if (bytes.size > 4 && Visuals.restore(h, look, bytes)) { loaded += look; return false }  // used from the next picture on
            f.delete()
        }
        build(look)
        return false
    }
    private fun build(look: String) {
        if (!givesOut) return self(look)
        if (!building.add(look)) return
        val to = File(kept ?: return, look)
        try { builder.execute {
            val why = arrayOfNulls<String>(1)
            val from = SystemClock.elapsedRealtime()
            var fail = ""
            val done = try { val g = Gl(); try { g.current(null); Visuals.build(look, Visuals.shader(app, look), why) } finally { g.close() } } catch (e: IllegalStateException) { fail = e.message ?: "no graphics"; null }
            Log.i("HEM", "visuals: $look built in ${SystemClock.elapsedRealtime() - from} ms, ${done?.size} bytes ${why[0] ?: fail}")
            if (done != null && done.isNotEmpty()) try { val part = File(to.path + ".part"); part.writeBytes(done); part.renameTo(to) } catch (_: java.io.IOException) { }
            work.post {
                building -= look
                if (gone) return@post
                if (done == null) return@post if (why[0] != null) leaveOut(look, why[0]!!) else self(look)
                if (done.isEmpty()) givesOut = false
                if (to.length() <= 4) self(look)
            }
        } } catch (_: RejectedExecutionException) { building -= look }
    }
    /** This phone does not hand out finished programs: the painter builds it itself. */
    private fun self(look: String) { if (gl != null && look !in loaded && slow.add(look)) Visuals.warm(h, look, Visuals.shader(app, look)) }

    /** The next one is ready and there is time: build the others too, one by one, so each only has to be built once. */
    private fun ahead() {
        if (!givesOut || hot || building.isNotEmpty() || slow.isNotEmpty() || shown < 2) return
        val k = kept ?: return
        val l = Visuals.looks(app).firstOrNull { it.id !in broken && it.id !in loaded && !File(k, it.id).exists() } ?: return
        build(l.id)
    }

    private fun leaveOut(look: String, why: String) {
        Log.w("HEM", "visuals: $look is left out: $why")
        broken[look] = why
        if (asked?.look?.id == look) asked = null
        deal(); tellLeft()
    }
    private fun tellLeft() { val m = broken.toMap(); main.post { left = m.mapKeys { (k, _) -> Visuals.looks(app).first { it.id == k }.name } } }
    private fun tell(v: Version?) { val none = v == null && Visuals.peek(h) == null; main.post { if (v != null) { playing = v; waiting = false }; empty = none } }

    // ---- how big it is drawn, remembered for each look and size
    private fun startScale(v: Version) {
        val s = memory.getFloat("size.${v.look.id}.$full", v.look.start)
        Visuals.setScale(h, if (hot) s / 2 else s, !hot)
    }
    private fun keepScale() { val v = now ?: return; if (!hot && gl != null && shown > 3) memory.edit().putFloat("size.${v.look.id}.$full", Visuals.scale(h)).apply() }
    private fun note() {
        val v = now ?: return
        if (hot || frames < 30 || spent < 2) return
        val fps = (frames / spent).toFloat()
        memory.edit().putFloat("fps.${v.look.id}", fps).apply()
        // It crawls even at its smallest, while most others run well: it is this look, not the phone being busy.
        if (fps < 15 && Visuals.scale(h) < .17f && Visuals.looks(app).count { memory.getFloat("fps.${it.id}", 0f) > 30 } >= 5) {
            memory.edit().putStringSet("tooSlow", memory.getStringSet("tooSlow", emptySet())!! + v.look.id).apply()
            leaveOut(v.look.id, SLOW)
        }
    }

    // ---- hearing: the phone's own analyzer
    private fun listen(t: Long) {
        if (!music || !mayHear) return deaf()
        if (ear == null) {
            if (t < earAgain) return
            earAgain = t + 2_000_000_000L
            ear = try { Visualizer(0).also { it.captureSize = Visualizer.getCaptureSizeRange()[1]; it.scalingMode = Visualizer.SCALING_MODE_NORMALIZED; it.enabled = true; wave = ByteArray(it.captureSize) } } catch (_: RuntimeException) { null }
        }
        val e = ear ?: return
        if (try { e.getWaveForm(wave) != Visualizer.SUCCESS } catch (_: IllegalStateException) { true }) deaf()
    }
    private fun deaf() { ear?.release(); ear = null }

    // ---- the picture for Photo Star, Photo Storm and Photo Tunnel: the owner's, else the crown from our badge (only the tunnel plays then)
    private fun loadPhoto() {
        val own = photoFile(app)
        val b = if (own.exists()) BitmapFactory.decodeFile(own.path) else null
        if (photoOn != (b != null)) { photoOn = b != null; Visuals.havePhoto(h, photoOn) }
        if (gl == null) return
        val p = b ?: crown(app)
        val raw = ByteBuffer.allocate(p.width * p.height * 4)
        p.copy(Bitmap.Config.ARGB_8888, false).copyPixelsToBuffer(raw)
        Visuals.photo(h, raw.array(), p.width, p.height)
    }

    companion object {
        private const val SLOW = "Too slow on this phone, even at its smallest"
        fun photoFile(c: Context) = File(c.filesDir, "photo.png")
        private val Crown = listOf(615f to 0f, 615f to 41f, 626f to 71f, 642f to 98f, 656f to 96f, 671f to 103f, 692f to 97f, 720f to 94f, 747f to 96f, 767f to 102f, 780f to 110f, 783f to 120f, 791f to 100f, 796f to 96f, 806f to 72f, 826f to 40f, 826f to 0f)
        internal fun crown(c: Context): Bitmap {
            val o = BitmapFactory.Options().apply { inScaled = false }
            val frame = BitmapFactory.decodeResource(c.resources, R.drawable.armor_frame, o)
            val k = frame.width / 1440f
            val out = Bitmap.createBitmap(512, 512, Bitmap.Config.ARGB_8888)
            // The outline of the crown in the artwork, so nothing of the frame behind it comes along.
            val around = Path()
            Crown.forEachIndexed { i, (x, y) -> if (i == 0) around.moveTo(x, y) else around.lineTo(x, y) }
            around.close()
            Canvas(out).run {
                val big = 480 / 212f
                translate(16f, 256 - 122 * big / 2); scale(big, big); translate(-615f, 0f)
                clipPath(around)
                drawBitmap(frame, null, RectF(0f, 0f, 1440f, frame.height / k), Paint(Paint.FILTER_BITMAP_FLAG))
            }
            return out
        }
        /** Keeps a copy of the picked photo, small enough for any phone. False if it cannot be read. */
        fun keepPhoto(c: Context, from: android.net.Uri): Boolean = try {
            val b = ImageDecoder.decodeBitmap(ImageDecoder.createSource(c.contentResolver, from)) { d, i, _ ->
                d.allocator = ImageDecoder.ALLOCATOR_SOFTWARE
                val k = 1024f / max(i.size.width, i.size.height)
                if (k < 1) d.setTargetSize(max(1, (i.size.width * k).toInt()), max(1, (i.size.height * k).toInt()))
            }
            val part = File(photoFile(c).path + ".part")
            part.outputStream().use { b.compress(Bitmap.CompressFormat.PNG, 100, it) }
            part.renameTo(photoFile(c))
        } catch (_: java.io.IOException) { false } catch (_: RuntimeException) { false }
    }
}

/** An OpenGL ES 3 context of our own. One for each thread that uses it. */
private class Gl {
    private val d: EGLDisplay = EGL14.eglGetDisplay(EGL14.EGL_DEFAULT_DISPLAY)
    private val config: EGLConfig
    private val context: EGLContext
    private val none: EGLSurface
    init {
        val v = IntArray(2)
        check(EGL14.eglInitialize(d, v, 0, v, 1)) { "no graphics" }
        val got = arrayOfNulls<EGLConfig>(1); val n = IntArray(1)
        val want = intArrayOf(EGL14.EGL_RED_SIZE, 8, EGL14.EGL_GREEN_SIZE, 8, EGL14.EGL_BLUE_SIZE, 8, EGL14.EGL_RENDERABLE_TYPE, 0x40, EGL14.EGL_SURFACE_TYPE, EGL14.EGL_WINDOW_BIT or EGL14.EGL_PBUFFER_BIT, EGL14.EGL_NONE)
        check(EGL14.eglChooseConfig(d, want, 0, got, 0, 1, n, 0) && n[0] > 0) { "no OpenGL ES 3" }
        config = got[0]!!
        context = EGL14.eglCreateContext(d, config, EGL14.EGL_NO_CONTEXT, intArrayOf(EGL14.EGL_CONTEXT_CLIENT_VERSION, 3, EGL14.EGL_NONE), 0)
        check(context != EGL14.EGL_NO_CONTEXT) { "no OpenGL ES 3 context" }
        none = EGL14.eglCreatePbufferSurface(d, config, intArrayOf(EGL14.EGL_WIDTH, 1, EGL14.EGL_HEIGHT, 1, EGL14.EGL_NONE), 0)
    }
    fun window(s: Surface): EGLSurface = EGL14.eglCreateWindowSurface(d, config, s, intArrayOf(EGL14.EGL_NONE), 0).also { check(it != null && it != EGL14.EGL_NO_SURFACE) { "the screen gave no surface" } }
    /** Null: nothing on the screen. */
    fun current(w: EGLSurface?) { val s = w ?: none; check(EGL14.eglMakeCurrent(d, s, s, context)) { "the context is gone" } }
    fun drop(w: EGLSurface) { EGL14.eglDestroySurface(d, w) }
    fun size(w: EGLSurface, what: Int) = IntArray(1).also { EGL14.eglQuerySurface(d, w, what, it, 0) }[0]
    private var error = EGL14.EGL_SUCCESS
    fun show(w: EGLSurface) = EGL14.eglSwapBuffers(d, w).also { if (!it) error = EGL14.eglGetError() }
    fun contextLost() = error == EGL14.EGL_CONTEXT_LOST
    fun close() {
        EGL14.eglMakeCurrent(d, EGL14.EGL_NO_SURFACE, EGL14.EGL_NO_SURFACE, EGL14.EGL_NO_CONTEXT)
        EGL14.eglDestroySurface(d, none); EGL14.eglDestroyContext(d, context)
        EGL14.eglReleaseThread()
    }
}
