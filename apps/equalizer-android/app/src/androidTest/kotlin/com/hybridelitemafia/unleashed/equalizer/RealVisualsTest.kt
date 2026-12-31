// HEM Unleashed. Copyright (C) 2026 Hybrid Elite Mafia. GPL-3.0-or-later.
package com.hybridelitemafia.unleashed.equalizer

import android.graphics.Bitmap
import android.media.*
import android.opengl.*
import android.util.Log
import androidx.compose.ui.test.*
import androidx.compose.ui.test.junit4.createAndroidComposeRule
import androidx.test.ext.junit.runners.AndroidJUnit4
import androidx.test.platform.app.InstrumentationRegistry
import androidx.test.rule.GrantPermissionRule
import org.junit.*
import org.junit.Assert.*
import org.junit.runner.RunWith
import java.io.File
import kotlin.math.*

/** The visuals in the real app: on, off, both sizes, votes, every look, and moving with real sound. */
@RunWith(AndroidJUnit4::class)
class RealVisualsTest {
    @get:Rule(order = 0) val may: GrantPermissionRule = GrantPermissionRule.grant(android.Manifest.permission.RECORD_AUDIO, *if (android.os.Build.VERSION.SDK_INT >= 33) arrayOf(android.Manifest.permission.POST_NOTIFICATIONS) else emptyArray())
    @get:Rule(order = 1) val rule = createAndroidComposeRule<MainActivity>()
    private val s get() = Store.saved
    private val app get() = rule.activity
    private val stage get() = app.stage!!
    private var track: AudioTrack? = null

    @Before fun fresh() {
        rule.runOnUiThread { Store.change { Saved(suggest = false, visualsSeconds = 0) } }
        until("the screen is drawn") { rule.onAllNodesWithText("Visuals").fetchSemanticsNodes().isNotEmpty() }
    }
    @After fun quiet() { track?.release() }

    private fun until(what: String, seconds: Int = 60, f: () -> Boolean) { val end = System.currentTimeMillis() + seconds * 1000L; while (!f()) { assertTrue(what, System.currentTimeMillis() < end); Thread.sleep(50); rule.waitForIdle() } }
    private fun key(label: String) { rule.onAllNodesWithContentDescription(label).filterToOne(hasClickAction()).performClick() }
    private fun word(t: String) { rule.onAllNodesWithText(t).filterToOne(hasClickAction() or hasAnyAncestor(hasClickAction())).performClick() }
    private fun runs(what: String, more: Int = 3) { val from = stage.drawn; until("$what: pictures keep coming", 90) { stage.drawn >= from + more } }
    /** A slow virtual phone sometimes gives no picture in time. */
    private fun picture(): Bitmap { repeat(8) { InstrumentationRegistry.getInstrumentation().uiAutomation.takeScreenshot()?.let { b -> return b }; Thread.sleep(1500) }; throw AssertionError("the phone gave no picture") }
    private fun keep(b: Bitmap, name: String) = File(File(app.getExternalFilesDir(null), "photos").apply { mkdirs() }, "$name.png").outputStream().use { b.compress(Bitmap.CompressFormat.PNG, 100, it) }
    /** Share of the points in the middle of the screen that are not black. */
    private fun lit(b: Bitmap): Double { val c = b.copy(Bitmap.Config.ARGB_8888, false); var n = 0; var all = 0
        for (y in b.height / 5 until b.height * 3 / 5 step 9) for (x in 9 until b.width step 9) { all++; val p = c.getPixel(x, y); if (max(p shr 16 and 255, max(p shr 8 and 255, p and 255)) > 12) n++ }
        return n / all.toDouble() }
    private fun thump() = sound { t -> val k = t % .5; .67 * exp(-k * 9) * sin(2 * PI * 60 * k) + .15 * sin(2 * PI * 1500 * k) }
    /** Plays one second over and over. */
    private fun sound(f: (Double) -> Double) {
        track?.release()
        val rate = 48000; val x = ShortArray(rate) { i -> (32000 * f(i / rate.toDouble())).toInt().toShort() }
        track = AudioTrack.Builder().setTransferMode(AudioTrack.MODE_STATIC).setBufferSizeInBytes(x.size * 2)
            .setAudioFormat(AudioFormat.Builder().setSampleRate(rate).setEncoding(AudioFormat.ENCODING_PCM_16BIT).setChannelMask(AudioFormat.CHANNEL_OUT_MONO).build())
            .setAudioAttributes(AudioAttributes.Builder().setUsage(AudioAttributes.USAGE_MEDIA).build()).build().also { it.write(x, 0, x.size); it.setLoopPoints(0, rate, -1); it.play() }
    }

    @Test fun onOffBothSizesAndVotes() {
        word("Visuals"); until("the first one starts", 120) { app.stage?.playing != null }
        runs("in the window")
        val first = stage.playing!!
        key("Like this one"); if (first.id != Version.OWN) assertTrue(first.id in s.liked)
        key("Next visual"); until("another one", 120) { stage.playing !== first }
        assertNotEquals("never the same look twice in a row", first.look.id, stage.playing!!.look.id)
        val second = stage.playing!!
        key("Nope, kick this one out"); assertTrue(second.id in s.kicked); assertFalse(second.id in s.liked)
        until("the next one starts right away", 120) { stage.playing !== second }

        key("Full screen"); rule.waitForIdle(); assertTrue(app.screens.full)
        runs("full screen")
        val third = stage.playing!!
        assertSame("the show goes on", third, stage.playing)
        rule.mainClock.advanceTimeBy(3200)
        until("the buttons go away") { rule.onAllNodesWithContentDescription("Like this one").fetchSemanticsNodes().isEmpty() }
        key("Visuals, full screen"); rule.waitForIdle(); assertTrue("the first tap only brings them back", app.screens.full)
        rule.onNodeWithContentDescription("Like this one").assertExists()
        key("Leave full screen"); rule.waitForIdle(); assertFalse(app.screens.full); assertTrue(app.screens.visuals)
        runs("back in the window")
        key("Visuals"); rule.waitForIdle(); assertTrue("a tap on the picture fills the phone", app.screens.full)
        rule.runOnUiThread { app.onBackPressedDispatcher.onBackPressed() }; rule.waitForIdle(); assertFalse(app.screens.full)
        word("Visuals"); rule.waitForIdle(); assertFalse(app.screens.visuals)
        Thread.sleep(500); val still = stage.drawn; Thread.sleep(1500); assertEquals("nothing is drawn when they are off", still, stage.drawn)
        rule.onNodeWithContentDescription("Equalizer curve").assertExists()
        // Opens in the size that was picked, and that is remembered.
        rule.runOnUiThread { Store.change { it.copy(visualsFull = true) } }; rule.waitForIdle()
        word("Visuals"); rule.waitForIdle(); assertTrue(app.screens.full)
        rule.runOnUiThread { app.onBackPressedDispatcher.onBackPressed() }; rule.waitForIdle(); assertFalse(app.screens.visuals)
        val b = Store.text(); rule.runOnUiThread { val had = s; Store.change { Saved() }; assertTrue(Store.restore(b)); assertEquals(had, s) }
    }

    /** Every look on this phone's own graphics: builds, runs, and is not black. */
    @Test fun everyLook() {
        val from = InstrumentationRegistry.getArguments().getString("from")?.toInt() ?: 0; val to = InstrumentationRegistry.getArguments().getString("to")?.toInt() ?: 99
        val looks = Visuals.looks(app)
        assertEquals(51, looks.size); assertEquals(430, Visuals.versions(app).size)
        word("Visuals"); until("the first one starts", 120) { app.stage?.playing != null }
        key("Full screen")
        thump()
        val dark = ArrayList<String>()
        for ((i, l) in looks.withIndex()) if (i in from..to) {
            val v = Visuals.versions(app).first { it.look === l }
            rule.runOnUiThread { stage.play(v) }
            until("${l.id} starts", 120) { stage.playing === v || stage.left.isNotEmpty() }
            assertTrue("${stage.left}", stage.left.isEmpty())
            runs(l.id, 12)
            val b = picture(); keep(b, "look-${l.id}")
            val share = lit(b); Log.i("HEM", "visuals test: ${l.id} lit $share")
            if (share < .02) dark += l.id
        }
        assertEquals("black ones", emptyList<String>(), dark)
    }

    /** Through the phone's own analyzer: bass pulses, a voice swirls, a snare pushes the spin. It never spins backwards, and settles when the music stops. */
    @Test fun grooves() {
        word("Visuals"); until("the first one starts", 120) { app.stage?.playing != null }
        val noise = java.util.Random(1).let { r -> DoubleArray(48000) { r.nextGaussian() } }
        var spin = 0f
        /** The most of swirl, pulse and voice, and the spin for each picture. */
        fun most(what: String): FloatArray {
            val from = stage.drawn; var at = from; val first = stage.move[0]; val top = FloatArray(4); val end = System.currentTimeMillis() + 60_000
            while (at < from + 40 && System.currentTimeMillis() < end) {
                if (stage.drawn != at) { at = stage.drawn; val m = stage.move.clone(); assertTrue("backwards: $spin to ${m[0]}", m[0] >= spin); spin = m[0]; for (k in 1..3) top[k] = max(top[k], abs(m[k])) }
                Thread.sleep(3)
            }
            top[0] = (spin - first) / (at - from); Log.i("HEM", "visuals test: groove with $what: ${top.toList()} in ${at - from} pictures"); return top
        }
        fun play(what: String, f: (Double) -> Double): FloatArray { sound(f); until("they hear the $what", 60) { stage.hears > .05f }; Thread.sleep(3000); return most(what) }
        val quiet = most("nothing")
        val bass = play("bass drum") { t -> .8 * sin(2 * PI * 60 * t) * exp(-(t % .5) * 14) }
        val snare = play("snare") { t -> val k = t % .5; .3 * sin(2 * PI * 210 * t) * exp(-k * 16) + .2 * noise[(t * 48000).toInt() % 48000] * exp(-k * 14) }
        val voice = play("voice") { t -> (1..8).sumOf { .2 / it * sin(2 * PI * 294 * it * t) } * (.55 + .45 * sin(2 * PI * t)) }
        assertTrue("quiet pulses ${quiet[2]}", quiet[2] < .05f); assertTrue("bass pulses ${bass[2]}", bass[2] > .3f)
        assertTrue("snare spins ${snare[0]}, quiet ${quiet[0]}", snare[0] > 1.5f * quiet[0]); assertTrue("voice swirls ${voice[1]}", voice[1] > .1f)
        track!!.pause(); track!!.flush()
        until("it settles", 90) { stage.move.let { abs(it[1]) < .05f && it[2] < .05f && it[3] < .05f } }
        val still = stage.move[0]; runs("quiet again"); assertTrue("and goes on slowly", stage.move[0] > still)
    }

    /** The slider for it: in the menu, in the window and over the full screen, live, and remembered. */
    @Test fun grooveSlider() {
        val slide = "Groove: pulse, swirl, spin"
        fun set(v: Float) { rule.onAllNodesWithContentDescription(slide).filterToOne(SemanticsMatcher.keyIsDefined(androidx.compose.ui.semantics.SemanticsActions.SetProgress)).performSemanticsAction(androidx.compose.ui.semantics.SemanticsActions.SetProgress) { it(v) }; rule.waitForIdle() }
        fun live(percent: Int) { assertEquals(percent, s.visualsGroove); until("$percent percent gets to the picture", 60) { stage.grooving == percent / 100f } }
        assertEquals("starts at", 100, s.visualsGroove)
        word("Visuals"); until("the first one starts", 120) { app.stage?.playing != null }; runs("in the window"); live(100)
        key("Groove and shine"); rule.waitForIdle(); set(1f); live(200); key("Groove and shine"); rule.waitForIdle(); rule.onNodeWithContentDescription("Like this one").assertExists()
        key("Full screen"); rule.waitForIdle(); runs("full screen"); live(200)
        rule.onNodeWithText("200%").assertExists(); set(0f); live(0); set(.6f); live(120)
        key("Leave full screen"); rule.waitForIdle()
        rule.runOnUiThread { app.screens.tab = com.hybridelitemafia.unleashed.equalizer.ui.Tab.Menu; app.screens.sub = com.hybridelitemafia.unleashed.equalizer.ui.Sub.Visuals }; rule.waitForIdle()
        rule.onNodeWithText("120%").assertExists(); set(.8f); assertEquals(160, s.visualsGroove)
        // Remembered, and a like for one that is gone from the show does no harm and is not counted.
        rule.runOnUiThread { Store.change { it.copy(liked = setOf(Version.OWN, "neon-city-4"), kicked = setOf("neon-city-4")) } }; rule.waitForIdle()
        val b = Store.text(); rule.runOnUiThread { Store.change { Saved() }; assertTrue(Store.restore(b)) }; assertEquals(160, s.visualsGroove)
        // Where the old shake slider stood does not count.
        val was3 = b.replace("\"groove\"", "\"shake\""); assertNotEquals(b, was3); rule.runOnUiThread { assertTrue(Store.restore(was3)) }; assertEquals(100, s.visualsGroove)
        assertEquals(1, Visuals.known(app, s.liked)); assertEquals(0, Visuals.known(app, s.kicked))
        rule.runOnUiThread { Store.change { it.copy(liked = setOf("neon-city-4"), kicked = emptySet(), visualsOnlyLiked = true) }; app.screens.sub = null; app.screens.tab = com.hybridelitemafia.unleashed.equalizer.ui.Tab.Eq }; rule.waitForIdle()
        val was = stage.playing; key("Next visual"); until("the show goes on", 120) { stage.playing !== was }; runs("after it")
    }

    /** The 3D shine slider: live in all three places, remembered, and dim where a visual has no shine. */
    @Test fun shineSlider() {
        val set = SemanticsMatcher.keyIsDefined(androidx.compose.ui.semantics.SemanticsActions.SetProgress)
        fun slider() = rule.onAllNodesWithContentDescription("3D shine").filterToOne(SemanticsMatcher.keyIsDefined(androidx.compose.ui.semantics.SemanticsProperties.ProgressBarRangeInfo))
        fun set(v: Float) { slider().assert(set).performSemanticsAction(androidx.compose.ui.semantics.SemanticsActions.SetProgress) { it(v) }; rule.waitForIdle() }
        fun live(percent: Int) { assertEquals(percent, s.visualsShine); until("$percent percent gets to the picture", 60) { stage.shining == percent / 100f } }
        fun go(id: String) { val v = Visuals.versions(app).first { it.id == id }; rule.runOnUiThread { stage.play(v) }; until("$id starts", 120) { stage.playing === v }; rule.waitForIdle() }
        val all = Visuals.versions(app)
        assertEquals("looks with the shine", 33, Visuals.looks(app).count { it.shiny }); assertFalse("his own truck stays plain", all.first { it.id == Version.OWN }.shines)
        assertEquals("starts at", 100, s.visualsShine)
        word("Visuals"); until("the first one starts", 120) { app.stage?.playing != null }
        go("wax-1"); live(100); key("Groove and shine"); rule.waitForIdle(); set(.5f); live(50)
        for (id in listOf("rig-3d-1", Version.OWN)) { go(id); slider().assert(!set); slider().assertIsNotEnabled() }
        go("wax-1"); slider().assert(set)
        key("Visuals"); rule.waitForIdle(); assertTrue(app.screens.full); set(0f); live(0); rule.onNodeWithText("0%").assertExists(); key("Leave full screen"); rule.waitForIdle()
        rule.runOnUiThread { app.screens.tab = com.hybridelitemafia.unleashed.equalizer.ui.Tab.Menu; app.screens.sub = com.hybridelitemafia.unleashed.equalizer.ui.Sub.Visuals }; rule.waitForIdle()
        set(.8f); assertEquals(80, s.visualsShine); assertEquals("the other slider stays", 100, s.visualsGroove)
        val b = Store.text(); rule.runOnUiThread { Store.change { Saved() }; assertTrue(Store.restore(b)) }; assertEquals(80, s.visualsShine)
    }

    /** Drawn by this phone's graphics without a screen: the shine changes a picture that has it, and nothing on the ones that do not. */
    @Test fun shineInThePicture() {
        val d = EGL14.eglGetDisplay(EGL14.EGL_DEFAULT_DISPLAY); val n = IntArray(1); val got = arrayOfNulls<EGLConfig>(1)
        EGL14.eglInitialize(d, IntArray(1), 0, IntArray(1), 0)
        EGL14.eglChooseConfig(d, intArrayOf(EGL14.EGL_RED_SIZE, 8, EGL14.EGL_GREEN_SIZE, 8, EGL14.EGL_BLUE_SIZE, 8, EGL14.EGL_RENDERABLE_TYPE, 0x40, EGL14.EGL_SURFACE_TYPE, EGL14.EGL_PBUFFER_BIT, EGL14.EGL_NONE), 0, got, 0, 1, n, 0)
        val c = EGL14.eglCreateContext(d, got[0], EGL14.EGL_NO_CONTEXT, intArrayOf(EGL14.EGL_CONTEXT_CLIENT_VERSION, 3, EGL14.EGL_NONE), 0)
        val w = EGL14.eglCreatePbufferSurface(d, got[0], intArrayOf(EGL14.EGL_WIDTH, 160, EGL14.EGL_HEIGHT, 160, EGL14.EGL_NONE), 0)
        assertTrue(EGL14.eglMakeCurrent(d, w, w, c))
        val all = Visuals.versions(app)
        fun draw(v: Version, shine: Float): ByteArray {
            val h = Visuals.make()
            Visuals.show(h, all.map { it.look.id }.toTypedArray(), IntArray(all.size) { all[it].number }, FloatArray(all.size * 11) { all[it / 11].mix[it % 11] }, emptyArray(), 1)
            Visuals.painter(h, true); Visuals.screen(h, 160, 160); Visuals.setScale(h, 1f, false)
            Visuals.warm(h, v.look.id, Visuals.shader(app, v.look.id)); assertEquals("", Visuals.use(h, v.look.id))
            repeat(4) { Visuals.draw(h, v.index, null, 48000, 1 / 60.0, 1f, shine) }
            val b = java.nio.ByteBuffer.allocateDirect(160 * 160 * 4); GLES30.glReadPixels(0, 0, 160, 160, GLES30.GL_RGBA, GLES30.GL_UNSIGNED_BYTE, b)
            Visuals.painter(h, false); Visuals.free(h); return ByteArray(b.capacity()).also { b.get(it) }
        }
        try { for ((id, has) in listOf("wax-1" to true, "disco-ball-1" to true, "rig-3d-1" to false, Version.OWN to false)) {
            val v = all.first { it.id == id }; val a = draw(v, 0f); val b = draw(v, 1f)
            val much = a.indices.sumOf { abs((a[it].toInt() and 255) - (b[it].toInt() and 255)) } / (a.size * 255.0)
            Log.i("HEM", "visuals test: the shine changes $id by $much"); if (has) assertTrue("$id $much", much > .002) else assertEquals(id, 0.0, much, 0.0)
        } } finally { EGL14.eglMakeCurrent(d, EGL14.EGL_NO_SURFACE, EGL14.EGL_NO_SURFACE, EGL14.EGL_NO_CONTEXT); EGL14.eglDestroySurface(d, w); EGL14.eglDestroyContext(d, c) }
    }

    @Test fun hearsTheMusic() {
        word("Visuals"); until("the first one starts", 120) { app.stage?.playing != null }
        runs("quiet"); val quiet = stage.hears
        thump(); until("they hear it", 30) { stage.hears > .1f }
        Log.i("HEM", "visuals test: quiet $quiet, with sound ${stage.hears}")
        track!!.pause(); track!!.flush(); until("and calm down after", 30) { stage.hears < .1f }
    }
}
