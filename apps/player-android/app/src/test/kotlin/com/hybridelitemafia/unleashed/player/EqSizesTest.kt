// HEM Unleashed. Copyright (C) 2026 Hybrid Elite Mafia. GPL-3.0-or-later.
package com.hybridelitemafia.unleashed.player

import androidx.activity.ComponentActivity
import androidx.compose.runtime.*
import androidx.compose.ui.platform.LocalDensity
import androidx.compose.ui.test.junit4.createAndroidComposeRule
import androidx.compose.ui.unit.Density
import com.hybridelitemafia.unleashed.player.ui.*
import org.junit.*
import org.junit.runner.RunWith
import org.robolectric.*
import org.robolectric.annotation.*

/** The equalizer page on many screens and text sizes, with every kind of setting on it. Opening it must never fail. */
@RunWith(ParameterizedRobolectricTestRunner::class)
@GraphicsMode(GraphicsMode.Mode.NATIVE)
@Config(sdk = [36])
class EqSizesTest(private val size: String) {
    companion object {
        @JvmStatic @ParameterizedRobolectricTestRunner.Parameters(name = "{0}")
        fun sizes() = listOf("w412dp-h892dp-560dpi", "w384dp-h832dp-450dpi", "w360dp-h780dp-480dpi", "w320dp-h693dp-540dpi", "w892dp-h412dp-land-560dpi", "w693dp-h320dp-land-540dpi", "w360dp-h320dp-xhdpi")
    }
    @get:Rule(order = 0) val screen = object : org.junit.rules.ExternalResource() { override fun before() { RuntimeEnvironment.setQualifiers(size) } }
    @get:Rule(order = 1) val rule = createAndroidComposeRule<ComponentActivity>()
    private object P : PlayerActions
    private object E : EqActions

    @Test fun opens() {
        Armor.chip = false
        val hz = List(10) { 31.25 * (1 shl it) }
        val song = PlayerState(SongRow(1, "Test song with quite a long name", "Test artist", "", 150_000, "FLAC"), true, 1000, 150_000, "WAV", FloatArray(400) { .5f }, Rate.Like)
        val bands = List(10) { BandView("Peak", "L+R", 20.0 + it * 2600, if (it % 2 == 0) 15f else -15f, if (it == 0) .1f else 12f, BandColors[it % BandColors.size]) }
        val plain = EqState(sliderHz = hz, sliderDb = List(10) { 15f }, preamp = 24f, preset = "Sony WH-1000XM5 (oratory1990)", changed = true, output = "WH-1000XM5", curve = FloatArray(200) { 15f }, spectrum = FloatArray(64) { 1f }, limiting = true)
        val kinds = listOf(EqState(), plain, plain.copy(on = false, limiter = false), plain.copy(sliderHz = List(32) { 30.0 + it }, sliderDb = List(32) { -15f }), plain.copy(parametric = true), plain.copy(parametric = true, bands = bands), plain.copy(parametric = true, bands = bands, curve = FloatArray(0), spectrum = FloatArray(0)))
        var kind by mutableStateOf(kinds[0]); var text by mutableFloatStateOf(1f)
        rule.setContent { val d = LocalDensity.current; CompositionLocalProvider(LocalDensity provides Density(d.density, text)) { ArmorFrame(now = true) { EqScreen(kind, E, song, P, {}) } } }
        for (t in listOf(1f, 1.3f, 2f)) for (k in kinds) {
            rule.runOnUiThread { text = t; kind = k }; rule.waitForIdle()
            rule.runOnUiThread { val v = rule.activity.window.decorView; v.draw(android.graphics.Canvas(android.graphics.Bitmap.createBitmap(v.width, v.height, android.graphics.Bitmap.Config.ARGB_8888))) }
        }
    }
}
