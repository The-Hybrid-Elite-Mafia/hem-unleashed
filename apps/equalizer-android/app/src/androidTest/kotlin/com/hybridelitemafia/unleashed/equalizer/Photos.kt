// HEM Unleashed. Copyright (C) 2026 Hybrid Elite Mafia. GPL-3.0-or-later.
package com.hybridelitemafia.unleashed.equalizer

import android.graphics.Bitmap
import android.media.*
import androidx.test.core.app.ActivityScenario
import androidx.test.ext.junit.runners.AndroidJUnit4
import androidx.test.platform.app.InstrumentationRegistry
import androidx.test.rule.GrantPermissionRule
import com.hybridelitemafia.unleashed.equalizer.ui.*
import org.junit.*
import org.junit.runner.RunWith
import java.io.File
import kotlin.math.*

/** Takes pictures of the real, running app while a real test sound plays, so what it shows is what the phone does. Run by name. */
@RunWith(AndroidJUnit4::class)
class Photos {
    @get:Rule val may: GrantPermissionRule = GrantPermissionRule.grant(android.Manifest.permission.RECORD_AUDIO, *if (android.os.Build.VERSION.SDK_INT >= 33) arrayOf(android.Manifest.permission.POST_NOTIFICATIONS) else emptyArray())
    private lateinit var app: MainActivity
    private var track: AudioTrack? = null
    private val folder by lazy { File(app.getExternalFilesDir(null), "photos").apply { mkdirs() } }

    /** Pink-like noise: every octave as loud as the next, like music on average. */
    private fun play() {
        val r = java.util.Random(1); val rate = 48000; val low = DoubleArray(7); val k = doubleArrayOf(.99886, .99332, .969, .8665, .55, -.7616, 0.0); val g = doubleArrayOf(.0555179, .0750759, .153852, .3104856, .5329522, -.016898, .5362)
        val x = ShortArray(rate * 4) { val w = r.nextGaussian(); for (i in 0..6) low[i] = k[i] * low[i] + g[i] * w; (low.sum() * 1500).coerceIn(-32000.0, 32000.0).toInt().toShort() }
        track = AudioTrack.Builder().setTransferMode(AudioTrack.MODE_STATIC).setBufferSizeInBytes(x.size * 2)
            .setAudioFormat(AudioFormat.Builder().setSampleRate(rate).setEncoding(AudioFormat.ENCODING_PCM_16BIT).setChannelMask(AudioFormat.CHANNEL_OUT_STEREO).build())
            .setAudioAttributes(AudioAttributes.Builder().setUsage(AudioAttributes.USAGE_MEDIA).build()).build().also { it.write(x, 0, x.size); it.setLoopPoints(0, rate * 2, -1); it.play() }
    }
    private val again by lazy { Bitmap.createBitmap(1, 1, Bitmap.Config.ARGB_8888) } // a slow phone sometimes gives no picture in time
    @After fun quiet() { track?.release() }

    private fun ui(f: com.hybridelitemafia.unleashed.equalizer.ui.Screens.() -> Unit) = app.runOnUiThread { app.screens.f() }
    private fun shot(name: String) {
        Thread.sleep(6000) // a virtual phone draws slowly
        val u = InstrumentationRegistry.getInstrumentation().uiAutomation
        val b = generateSequence { u.takeScreenshot() ?: null.also { Thread.sleep(2000) } ?: again }.take(10).firstOrNull { it !== again } ?: error("the phone gave no picture")
        File(folder, "$name.png").outputStream().use { b.compress(Bitmap.CompressFormat.PNG, 100, it) }
    }

    private fun find(n: android.view.accessibility.AccessibilityNodeInfo, name: String): android.view.accessibility.AccessibilityNodeInfo? =
        if (n.contentDescription == name) n else (0 until n.childCount).firstNotNullOfOrNull { i -> n.getChild(i)?.let { find(it, name) } }
    private fun press(name: String) { InstrumentationRegistry.getInstrumentation().uiAutomation.rootInActiveWindow?.let { find(it, name) }?.performAction(android.view.accessibility.AccessibilityNodeInfo.ACTION_CLICK); Thread.sleep(4000) }

    /** The visuals, in both sizes, upright and sideways, and their pages. */
    @Test fun visuals() {
        ActivityScenario.launch(MainActivity::class.java).use { sc ->
            sc.onActivity { app = it; Store.change { Saved(suggest = false, visualsSeconds = 0, liked = setOf(Version.OWN, "knotwork-2", "wax-1"), kicked = setOf("wax-2")) } }
            play()
            fun look(id: String) { val v = Visuals.versions(app).first { it.id == id }; ui { play(v) }
                val end = System.currentTimeMillis() + 90_000; while (app.stage?.playing !== v) { check(System.currentTimeMillis() < end) { "$id never came" }; Thread.sleep(200) }; Thread.sleep(8000) }
            look(Version.OWN); shot("v1-window")
            press("Groove and shine"); shot("v1-groove")
            ui { full(true) }; Thread.sleep(3000); shot("v2-full")
            ui { letHear() }; shot("v3-full-asks"); ui { over = null }
            ui { full(false); tab = Tab.Menu; sub = Sub.Visuals }; shot("v4-menu")
            for (p in listOf(Sub.Wall, Sub.Likes, Sub.Kicked)) { ui { sub = p }; shot("v5-${p.name.lowercase()}") }
            sc.onActivity { Store.change { it.copy(turn = Turn.Sideways) } }; Thread.sleep(12000)
            look("photo-tunnel-1".takeIf { t -> Visuals.versions(app).any { it.id == t } } ?: "planet-tunnel-1"); shot("v6-sideways-window")
            ui { full(true) }; shot("v7-sideways-full")
            sc.onActivity { Store.change { it.copy(turn = Turn.Follow) } }
        }
    }

    @Test fun all() {
        val hz = List(10) { 31.25 * 2.0.pow(it) }
        val mine = Sound(preamp = -5.0, sliders = hz.zip(listOf(6.0, 5.0, 3.0, 0.0, -2.0, -3.0, -1.0, 2.0, 4.0, 5.0)))
        ActivityScenario.launch(MainActivity::class.java).use { sc ->
            sc.onActivity { app = it; Store.change { Saved(suggest = false, sound = mine) }; Store.save("My sound") }
            play()
            val end = System.currentTimeMillis() + 40_000
            while (!(Store.now.playing && Store.now.taken && app.bars.levels.isNotEmpty())) { check(System.currentTimeMillis() < end) { "never started: ${Store.now}" }; Thread.sleep(200) }
            Thread.sleep(15000)
            shot("01-eq")
            ui { page(EqPage.Tone) }; shot("02-tone")
            ui { page(EqPage.Comp); Store.change { it.copy(squeeze = Squeeze(on = true, gain = 6.0)) } }; shot("03-compressor")
            ui { page(EqPage.Eq); Store.sound(Sound(parametric = true, preamp = -5.0, bands = listOf(Band(4, hz = 60.0, db = 5.0, q = .7), Band(hz = 180.0, db = -3.0), Band(hz = 900.0, db = -2.0, q = 1.2), Band(hz = 3200.0, db = 3.5, q = 1.8)))) }; shot("04-bands")
            ui { Store.load("My sound"); eqMenu() }; shot("05-pop-up")
            ui { over = null; tab(Tab.Presets) }; shot("06-presets")
            ui { tab(Tab.Apps) }; shot("07-apps")
            ui { tab(Tab.Menu) }; shot("08-menu")
            ui { facts() }; shot("09-facts")
            ui { over = null; ask("Name of the preset", "My sound") { } }; shot("10-type")
            ui { over = null }
            for ((i, p) in Sub.entries.withIndex()) { ui { sub = p }; shot("${11 + i}-${p.name.lowercase()}") }
        }
    }
}
