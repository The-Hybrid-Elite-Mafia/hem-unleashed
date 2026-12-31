// HEM Unleashed. Copyright (C) 2026 Hybrid Elite Mafia. GPL-3.0-or-later.
package com.hybridelitemafia.unleashed.equalizer

import android.Manifest
import android.graphics.Bitmap
import android.graphics.BitmapFactory
import android.net.Uri
import android.os.ParcelFileDescriptor
import androidx.test.core.app.ActivityScenario
import androidx.test.ext.junit.runners.AndroidJUnit4
import androidx.test.platform.app.InstrumentationRegistry
import androidx.test.rule.GrantPermissionRule
import org.junit.*
import org.junit.Assert.*
import org.junit.runner.RunWith
import java.io.File
import kotlin.math.abs

/** More of the visuals, with the app running on the phone's own clock. */
@RunWith(AndroidJUnit4::class)
class RealCalmTest {
    @get:Rule val may: GrantPermissionRule = GrantPermissionRule.grant(Manifest.permission.RECORD_AUDIO, *if (android.os.Build.VERSION.SDK_INT >= 33) arrayOf(Manifest.permission.POST_NOTIFICATIONS) else emptyArray())
    private lateinit var app: MainActivity
    private val stage get() = app.stage!!
    private fun until(what: String, f: () -> Boolean) { val end = System.currentTimeMillis() + 120_000; while (!f()) { assertTrue(what, System.currentTimeMillis() < end); Thread.sleep(50) } }
    private fun runs(what: String, more: Int = 4) { val from = stage.drawn; until("$what: pictures keep coming") { stage.drawn >= from + more } }
    private fun shell(c: String) { ParcelFileDescriptor.AutoCloseInputStream(InstrumentationRegistry.getInstrumentation().uiAutomation.executeShellCommand(c)).use { it.readBytes() } }
    private fun open(seconds: Int = 0, f: () -> Unit) = ActivityScenario.launch(MainActivity::class.java).use { sc ->
        sc.onActivity { app = it; Store.change { Saved(suggest = false, visualsSeconds = seconds) } }
        f()
    }
    private fun ui(f: () -> Unit) = InstrumentationRegistry.getInstrumentation().runOnMainSync(f)
    private fun start() { ui { app.screens.visuals() }; until("the first one starts") { stage.playing != null }; runs("at first") }

    /** With "Remove animations" on they still run and change, without the melting. */
    @Test fun calmPhone() {
        shell("settings put global animator_duration_scale 0")
        try { open { start(); val a = stage.playing!!; ui { stage.next() }; until("another one") { stage.playing !== a }; runs("after the change"); assertEquals("a quarter of the groove", .25f, stage.grooving) } }
        finally { shell("settings put global animator_duration_scale 1") }
    }
    /** A new one by itself, every few seconds, and never one that was kicked out. */
    @Test fun changesByItself() = open(5) {
        start(); val seen = LinkedHashSet<String>()
        until("four different ones") { stage.playing?.let { seen += it.id }; seen.size >= 4 }
    }
    /** Home and back again: nothing is drawn while away, and the same one goes on. */
    @Test fun awayAndBack() = open {
        start(); val a = stage.playing
        shell("input keyevent KEYCODE_HOME"); until("away") { !app.bars.showing }; Thread.sleep(2500)
        val n = stage.drawn; Thread.sleep(3000); assertEquals("nothing is drawn while away", n, stage.drawn)
        shell("am start -n com.hybridelitemafia.unleashed.equalizer/.MainActivity"); until("back") { app.bars.showing }
        runs("back again"); assertSame(a, stage.playing)
    }
    /** Turned sideways and back while it fills the phone. */
    @Test fun sideways() = open {
        start(); ui { app.screens.full(true) }; runs("full")
        ui { Store.change { it.copy(turn = Turn.Sideways) } }; until("sideways") { app.window.decorView.let { it.width > it.height } }; runs("sideways", 6)
        ui { Store.change { it.copy(turn = Turn.Upright) } }; until("upright") { app.window.decorView.let { it.width < it.height } }; runs("upright", 6)
        ui { app.screens.full(false); Store.change { it.copy(turn = Turn.Follow) } }
    }
    /** A picked photo is kept, used, and taken out again. */
    @Test fun ownPicture() = open {
        val f = File(app.cacheDir, "test.png")
        Bitmap.createBitmap(3000, 2000, Bitmap.Config.ARGB_8888).apply { eraseColor(0xFF20C040.toInt()) }.let { b -> f.outputStream().use { b.compress(Bitmap.CompressFormat.PNG, 100, it) } }
        assertTrue(Stage.keepPhoto(app, Uri.fromFile(f)))
        val kept = BitmapFactory.decodeFile(Stage.photoFile(app).path); assertEquals(1024, kept.width); assertTrue("${kept.height}", abs(kept.height - 683) <= 1)
        File(app.cacheDir, "not.png").writeText("no"); assertFalse(Stage.keepPhoto(app, Uri.fromFile(File(app.cacheDir, "not.png"))))
        try { start(); for (id in listOf("photo-star-1", "photo-storm-1")) { val v = Visuals.versions(app).first { it.id == id }; ui { stage.play(v) }; until("$id starts") { stage.playing === v }; runs(id) } }
        finally { ui { app.dropPhoto() } }
        assertFalse(Stage.photoFile(app).exists())
    }
}
