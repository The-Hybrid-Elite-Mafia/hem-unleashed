// HEM Unleashed. Copyright (C) 2026 Hybrid Elite Mafia. GPL-3.0-or-later.
package com.hybridelitemafia.unleashed.equalizer

import android.graphics.Bitmap
import androidx.activity.ComponentActivity
import androidx.compose.ui.test.junit4.createAndroidComposeRule
import com.hybridelitemafia.unleashed.equalizer.ui.*
import org.junit.*
import org.junit.Assume.assumeTrue
import org.junit.runner.RunWith
import org.robolectric.RobolectricTestRunner
import org.robolectric.annotation.*
import java.io.File
import kotlin.math.*

/** Draws the app's real screens to pictures. Only runs when HEM_PICTURES names a folder. */
@RunWith(RobolectricTestRunner::class)
@GraphicsMode(GraphicsMode.Mode.NATIVE)
@Config(sdk = [36], qualifiers = "w412dp-h915dp-xxhdpi")
class Pictures {
    @get:Rule val rule = createAndroidComposeRule<ComponentActivity>()
    private val out = System.getenv("HEM_PICTURES")

    // apps.txt in the demo folder: name | when seen | on or off
    private val apps = (System.getenv("HEM_DEMO")?.let { File(it, "apps.txt") }?.takeIf { it.exists() }?.readLines()?.filter { it.isNotBlank() }
        ?: listOf("Music app|Playing now|on", "Radio app|Seen 5 minutes ago|on", "Video app|Seen today|off", "Web browser|Not a music app|off"))
        .map { l -> l.split("|").map { it.trim() }.let { AppRow(it[0], it[0], it[1], it[1] == "Playing now", it[2] == "on") } }

    private val mine = Sound(preamp = -5.0, sliders = listOf(6.0, 5.0, 3.0, 0.0, -2.0, -3.0, -1.0, 2.0, 4.0, 5.0).mapIndexed { i, g -> 31.25 * 2.0.pow(i) to g })
    private val free = Sound(parametric = true, preamp = -5.0, bands = listOf(Band(4, hz = 60.0, db = 5.0, q = .7), Band(hz = 180.0, db = -3.0), Band(hz = 900.0, db = -2.0, q = 1.2), Band(hz = 3200.0, db = 3.5, q = 1.8), Band(5, hz = 10000.0, db = 4.0, q = .7)))
    // Pretend sound for the pictures only; the app itself draws what the phone reports.
    private val playing = FloatArray(64) { i -> (.75f - i * .0075f) * (.55f + .45f * abs(sin(i * 12.9898) * 43758.5453 % 1).toFloat()) }
    private fun state(x: Sound) = EqState(target = apps[0].name, working = true, output = "Bluetooth", sound = x, curve = x.picture(), spectrum = { playing }, preset = "My sound")

    private fun shot(name: String, e: EqState) {
        assumeTrue(out != null)
        Armor.chip = false
        rule.setContent { ArmorFrame(now = true) { Main(e.copy(quote = Quotes.all[0]), object : EqActions {}) } }
        File(out!!).mkdirs()
        rule.waitForIdle()
        val pic = rule.runOnUiThread { rule.activity.window.decorView.let { v -> Bitmap.createBitmap(v.width, v.height, Bitmap.Config.ARGB_8888).also { v.draw(android.graphics.Canvas(it)) } } }
        File(out, "$name.png").outputStream().use { pic.compress(Bitmap.CompressFormat.PNG, 100, it) }
    }

    private val presets by lazy { listOf(PresetRow("My sound", true, "Bluetooth", mine)) + Native.builtIns.map { PresetRow(it.name, false, sound = it.sound) } }

    @Test fun eq() = shot("eq-1-sliders", state(mine))
    @Test fun bands() = shot("eq-2-bands", state(free))
    @Test fun tone() = state(mine.copy(bass = 6.0, treble = 3.0)).let { shot("eq-3-tone", it.copy(page = EqPage.Tone)) }
    @Test fun comp() = shot("eq-4-compressor", state(mine).copy(page = EqPage.Comp, squeeze = Squeeze(on = true, gain = 6.0)))
    @Test fun apps() = shot("eq-5-apps", state(mine).copy(tab = Tab.Apps, canPick = true, everything = false, apps = apps))
    @Test fun appsAll() = shot("eq-6-apps-everything", state(mine).copy(tab = Tab.Apps, target = ""))
    @Test fun presets() = shot("eq-7-presets", state(mine).copy(tab = Tab.Presets, presets = presets))
    @Test @Config(qualifiers = "w320dp-h568dp-xhdpi") fun small() = shot("eq-8-small", state(free))
    @Test @Config(qualifiers = "w320dp-h568dp-xhdpi") fun smallComp() = shot("eq-9-small-compressor", state(mine).copy(page = EqPage.Comp))
    @Test @Config(qualifiers = "w915dp-h412dp-land-xxhdpi") fun sideways() = shot("eq-10-sideways", state(mine))
    @Test @Config(qualifiers = "w915dp-h412dp-land-xxhdpi") fun sidewaysTone() = shot("eq-11-sideways-tone", state(mine).copy(page = EqPage.Tone))
    @Test @Config(qualifiers = "w800dp-h1280dp-xhdpi") fun tablet() = shot("eq-12-tablet", state(mine))

    @Test fun soundSurvivesPacking() { for (x in listOf(mine, free)) Assert.assertEquals(x, Sound.unpack(x.pack())) }
    @Test fun curveIsTheEngines() {
        val v = mine.picture(1000)
        for ((f, g) in mine.sliders) Assert.assertEquals("$f Hz", g, v[(ln(f / 20) / ln(1000.0) * 999).roundToInt()].toDouble(), .3)
    }
}
