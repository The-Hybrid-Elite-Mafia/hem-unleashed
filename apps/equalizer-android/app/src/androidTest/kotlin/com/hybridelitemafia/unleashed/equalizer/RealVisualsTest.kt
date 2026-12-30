// HEM Unleashed. Copyright (C) 2026 Hybrid Elite Mafia. GPL-3.0-or-later.
package com.hybridelitemafia.unleashed.equalizer

import android.graphics.Bitmap
import android.media.*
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
    private fun thump() {
        val rate = 48000; val x = ShortArray(rate) { i -> val t = i % (rate / 2) / rate.toDouble(); (22000 * exp(-t * 9) * sin(2 * PI * 60 * t) + 5000 * sin(2 * PI * 1500 * t)).toInt().toShort() }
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
        assertEquals(41, looks.size); assertEquals(371, Visuals.versions(app).size)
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

    @Test fun hearsTheMusic() {
        word("Visuals"); until("the first one starts", 120) { app.stage?.playing != null }
        runs("quiet"); val quiet = stage.hears
        thump(); until("they hear it", 30) { stage.hears > .1f }
        Log.i("HEM", "visuals test: quiet $quiet, with sound ${stage.hears}")
        track!!.pause(); track!!.flush(); until("and calm down after", 30) { stage.hears < .1f }
    }
}
