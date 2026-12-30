// HEM Unleashed. Copyright (C) 2026 Hybrid Elite Mafia. GPL-3.0-or-later.
package com.hybridelitemafia.unleashed.equalizer

import android.Manifest
import android.content.pm.PackageManager
import androidx.compose.ui.test.*
import androidx.compose.ui.test.junit4.createAndroidComposeRule
import androidx.test.ext.junit.runners.AndroidJUnit4
import org.junit.*
import org.junit.Assert.*
import org.junit.runner.RunWith

/** The owner said no to the permission. Run it after: adb shell pm revoke com.hybridelitemafia.unleashed.equalizer android.permission.RECORD_AUDIO */
@RunWith(AndroidJUnit4::class)
class RealNoMicTest {
    @get:Rule val rule = createAndroidComposeRule<MainActivity>()
    private fun until(what: String, f: () -> Boolean) { val end = System.currentTimeMillis() + 120_000; while (!f()) { assertTrue(what, System.currentTimeMillis() < end); Thread.sleep(50); rule.waitForIdle() } }

    @Test fun runsWithoutIt() {
        Assume.assumeTrue(rule.activity.checkSelfPermission(Manifest.permission.RECORD_AUDIO) != PackageManager.PERMISSION_GRANTED)
        rule.runOnUiThread { Store.change { Saved(suggest = false, visualsSeconds = 0) } }
        until("the screen is drawn") { rule.onAllNodesWithText("Visuals").fetchSemanticsNodes().isNotEmpty() }
        rule.onNodeWithText("Visuals").performClick(); rule.waitForIdle()
        rule.onNodeWithText("Android calls this the microphone. We only use it to see the music, never to record or listen to you.").assertExists()
        rule.onNodeWithText("Not now").performClick(); rule.waitForIdle()
        until("they start anyway") { rule.activity.stage?.playing != null }
        val stage = rule.activity.stage!!
        val from = stage.drawn; until("and keep running") { stage.drawn > from + 3 }
        assertFalse(stage.mayHear); assertEquals(0f, stage.hears)
        rule.onNodeWithText("Not moving with the music yet.").assertExists()
        rule.onNodeWithText("Let them hear it").performClick(); rule.waitForIdle()
        rule.onNodeWithText("Yes, move with the music").assertExists()
        rule.onNodeWithText("Not now").performClick(); rule.waitForIdle()
        // Asked by itself only the first time.
        rule.onNodeWithText("Visuals").performClick(); rule.waitForIdle(); rule.onNodeWithText("Visuals").performClick(); rule.waitForIdle()
        rule.onNodeWithText("Not now").assertDoesNotExist()
    }
}
