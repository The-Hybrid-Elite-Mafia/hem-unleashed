// HEM Unleashed. Copyright (C) 2026 Hybrid Elite Mafia. GPL-3.0-or-later.
package com.hybridelitemafia.unleashed.equalizer

import android.content.Context
import android.media.AudioManager
import androidx.compose.ui.semantics.SemanticsActions
import androidx.compose.ui.test.*
import androidx.compose.ui.test.junit4.createAndroidComposeRule
import androidx.test.ext.junit.runners.AndroidJUnit4
import androidx.test.rule.GrantPermissionRule
import org.junit.*
import org.junit.Assert.*
import org.junit.runner.RunWith

/** Uses the real app the way a finger does, and checks what each control changed. */
@RunWith(AndroidJUnit4::class)
class RealAppTest {
    @get:Rule(order = 0) val may: GrantPermissionRule = GrantPermissionRule.grant(android.Manifest.permission.RECORD_AUDIO, *if (android.os.Build.VERSION.SDK_INT >= 33) arrayOf(android.Manifest.permission.POST_NOTIFICATIONS) else emptyArray())
    @get:Rule(order = 1) val rule = createAndroidComposeRule<MainActivity>()
    private val s get() = Store.saved

    @Before fun fresh() {
        rule.runOnUiThread { Store.change { Saved(suggest = false) } }
        until("the screen is drawn") { rule.onAllNodesWithContentDescription("Equalizer").fetchSemanticsNodes().isNotEmpty() }
    }

    /** On small screens some of it has to be scrolled to first, as a finger would. */
    private fun SemanticsNodeInteraction.seen() = apply { try { performScrollTo() } catch (_: AssertionError) { }; rule.waitForIdle() }
    private fun tap(t: String) { rule.onAllNodesWithText(t).filterToOne(hasClickAction() or hasAnyAncestor(hasClickAction())).seen().performClick(); rule.waitForIdle() }
    private fun flip(label: String) { rule.onAllNodesWithContentDescription(label).filterToOne(hasClickAction()).seen().performClick(); rule.waitForIdle() }
    private fun turn(label: String, to: Float) { rule.onAllNodesWithContentDescription(label).onFirst().performSemanticsAction(SemanticsActions.SetProgress) { it(to) }; rule.waitForIdle() }
    private fun row(t: String) { rule.onAllNodes(hasScrollToNodeAction()).onLast().performScrollToNode(hasText(t)); tap(t) }
    private fun until(what: String, f: () -> Boolean) { val end = System.currentTimeMillis() + 60_000; while (!f()) { assertTrue(what, System.currentTimeMillis() < end); Thread.sleep(100); rule.waitForIdle() } }

    @Test fun equalizerPage() {
        flip("Equalizer"); assertFalse(s.on)
        until("the phone lets go when it is off") { !Store.now.attached }
        flip("Equalizer"); assertTrue(s.on)
        until("the phone takes the curve") { Store.now.taken && Store.now.points > 0 }
        rule.onAllNodesWithContentDescription("1K hertz").onFirst().seen().performTouchInput { swipe(center, topCenter, 600) }; rule.waitForIdle()
        assertTrue("dragging up boosts: ${s.sound.sliders[5]}", s.sound.sliders[5].second > 8)
        assertTrue(s.changed)
        turn("Preamp", .25f); assertEquals(-12.0, s.sound.preamp, .01)
        tap("Limit"); assertFalse(s.limiter)
        tap("Save"); tap("Save as a new preset")
        rule.onNode(hasSetTextAction()).performTextReplacement("Test one"); rule.onAllNodesWithText("Save").onLast().performClick(); rule.waitForIdle()
        assertEquals("Test one", s.preset); assertEquals(1, s.presets.size); assertFalse(s.changed)
        flip("Equalizer menu"); tap("Reset"); tap("Reset")
        assertTrue(s.sound.sliders.all { it.second == 0.0 }); assertTrue(s.limiter); assertEquals(1, s.presets.size)
        flip("Equalizer menu"); tap("Number of sliders"); tap("15"); assertEquals(15, s.sound.sliders.size)
    }
    @Test fun tooQuiet() {
        assertEquals("starts at its loudest", 2, s.drop)
        rule.runOnUiThread { Store.load("Bass Heavy"); Store.change { it.copy(drop = 0, squeeze = it.squeeze.copy(on = true)) } }; rule.waitForIdle()
        val curve = s.sound
        tap("Menu"); row("Too quiet?"); rule.onAllNodesWithText("The compressor is on", substring = true).onFirst().assertExists(); tap("Make it louder")
        assertEquals(2, s.drop); assertFalse(s.squeeze.on); assertEquals("the curve stays", curve, s.sound)
        // Settings from before get the loud start too; later choices are kept.
        val now = Store.text()
        rule.runOnUiThread { assertTrue(Store.restore(now.replace("\"version\": 2", "\"version\": 1").replace("\"drop\": 2", "\"drop\": 0"))) }; assertEquals(2, s.drop)
        rule.runOnUiThread { assertTrue(Store.restore(now.replace("\"drop\": 2", "\"drop\": 1"))) }; assertEquals(1, s.drop)
    }
    @Test fun freeBands() {
        flip("Equalizer menu"); tap("Use free bands"); assertTrue(s.sound.parametric)
        rule.onAllNodesWithText("Add", substring = true).onFirst().seen().performClick(); rule.waitForIdle()
        assertEquals(1, s.sound.bands.size)
        turn("Gain hertz", 6f); assertEquals(6.0, s.sound.bands[0].db, .01)
        turn("Freq", 0f); assertEquals(20.0, s.sound.bands[0].hz, .01)
        turn("Q", 1f); assertEquals(12.0, s.sound.bands[0].q, .01)
        tap("1. Peak"); tap("High shelf"); assertEquals(5, s.sound.bands[0].shape)
        tap("L+R"); tap("Right only"); assertEquals(2, s.sound.bands[0].side)
        flip("Menu for band 1"); tap("Lock"); turn("Freq", 1f); assertEquals("locked stays put", 20.0, s.sound.bands[0].hz, .01)
        flip("Menu for band 1"); tap("Turn off"); assertFalse(s.sound.bands[0].on)
        flip("Menu for band 1"); tap("Delete"); assertTrue(s.sound.bands.isEmpty())
    }
    @Test fun toneAndCompressor() {
        tap("Tone")
        for ((k, get) in listOf<Pair<String, () -> Double>>("Bass" to { s.sound.bass }, "Bass point" to { s.sound.bassHz }, "Bass width" to { s.sound.bassQ }, "Treble" to { s.sound.treble }, "Treble point" to { s.sound.trebleHz }, "Treble width" to { s.sound.trebleQ })) {
            turn(k, 0f); val low = get(); turn(k, 1f); assertTrue("$k turns", get() > low)
        }
        flip("Bass and treble"); assertFalse(s.sound.toneOn)
        turn("Balance", 0f); assertEquals(-1.0, s.balance, .01)
        val audio = rule.activity.getSystemService(Context.AUDIO_SERVICE) as AudioManager
        turn("Volume", 1f); until("phone volume goes to full") { audio.getStreamVolume(AudioManager.STREAM_MUSIC) == audio.getStreamMaxVolume(AudioManager.STREAM_MUSIC) }
        audio.setStreamVolume(AudioManager.STREAM_MUSIC, 3, 0); until("the knob follows the phone's own buttons") { Store.now.volume == 3 }
        tap("Comp"); flip("Compressor"); assertTrue(s.squeeze.on)
        for ((k, get) in listOf<Pair<String, () -> Double>>("Threshold" to { s.squeeze.threshold }, "Ratio" to { s.squeeze.ratio }, "Gain" to { s.squeeze.gain }, "Attack" to { s.squeeze.attack }, "Release" to { s.squeeze.release }, "Frequency" to { s.squeeze.hz }, "Knee" to { s.squeeze.knee }, "Noise gate" to { s.squeeze.gate }, "Expand" to { s.squeeze.expand })) {
            turn(k, 0f); val low = get(); turn(k, 1f); assertTrue("$k turns", get() > low)
        }
        until("the phone takes all of it") { Store.now.taken }
    }
    @Test fun appsPresetsAndSettings() {
        tap("Apps"); flip("Everything"); assertFalse(s.everything)
        tap("Presets"); tap("Bass Heavy"); assertEquals("Bass Heavy", s.preset)
        flip("Menu for Bass Heavy"); tap("Make a copy"); assertEquals("Bass Heavy 2", s.presets.single().name)
        flip("Menu for Bass Heavy 2"); rule.onAllNodesWithText("Load it with", substring = true).onLast().performClick(); rule.waitForIdle(); assertEquals("Bass Heavy 2", s.forKind.values.single())
        flip("Menu for Bass Heavy 2"); tap("Delete"); tap("Delete it"); assertTrue(s.presets.isEmpty() && s.forKind.isEmpty())
        tap("Menu"); row("Sound"); row("Room for boosts"); tap("Half"); assertEquals(1, s.drop)
        row("Curve detail"); tap("Quick"); assertEquals(Detail.Quick, s.detail); until("reloads finer or coarser") { Store.now.taken || !s.everything }
        row("Save changes by itself"); assertTrue(s.autoSave)
        flip("Back"); row("Headphones"); rule.onNode(hasSetTextAction()).performTextReplacement("sony wh-1000xm5"); until("finds headphones") { rule.onAllNodesWithText("Sony WH-1000XM5", substring = true).fetchSemanticsNodes().isNotEmpty() }
        flip("Back"); row("Look"); row("Daily quote"); assertFalse(s.quote); flip("Back")
        row("Headphones and buttons"); row("Pause at zero volume"); assertTrue(s.pauseAtZero); flip("Back")
        val b = Store.text(); rule.runOnUiThread { Store.change { Saved(suggest = false) }; assertTrue(Store.restore(b)) }; assertEquals(1, s.drop); assertTrue(s.pauseAtZero)
        rule.runOnUiThread { assertFalse("strangers' files are refused", Store.restore("{}")) }
    }
}
