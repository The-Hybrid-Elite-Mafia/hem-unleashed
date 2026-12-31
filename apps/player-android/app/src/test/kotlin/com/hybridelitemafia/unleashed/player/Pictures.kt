// HEM Unleashed. Copyright (C) 2026 Hybrid Elite Mafia. GPL-3.0-or-later.
package com.hybridelitemafia.unleashed.player

import android.graphics.Bitmap
import android.graphics.BitmapFactory
import androidx.activity.ComponentActivity
import androidx.compose.runtime.Composable
import androidx.compose.runtime.CompositionLocalProvider
import androidx.compose.ui.graphics.ImageBitmap
import androidx.compose.ui.graphics.asImageBitmap
import androidx.compose.ui.test.junit4.createAndroidComposeRule
import com.hybridelitemafia.unleashed.player.ui.*
import org.junit.Assume.assumeTrue
import org.junit.Rule
import org.junit.Test
import org.junit.runner.RunWith
import org.robolectric.RobolectricTestRunner
import org.robolectric.annotation.Config
import org.robolectric.annotation.GraphicsMode
import java.io.File
import kotlin.math.*

/** Draws the app's real screens to pictures. Only runs when HEM_PICTURES names a folder. */
@RunWith(RobolectricTestRunner::class)
@GraphicsMode(GraphicsMode.Mode.NATIVE)
@Config(sdk = [36], qualifiers = "w412dp-h915dp-xxhdpi")
class Pictures {
    @get:Rule val rule = createAndroidComposeRule<ComponentActivity>()
    private val out = System.getenv("HEM_PICTURES")
    private val demo = System.getenv("HEM_DEMO")?.let(::File)

    // songs.txt in the demo folder: title | artist | seconds | type | cover file
    private val songs: List<SongRow> = demo?.resolve("songs.txt")?.takeIf { it.exists() }?.readLines()?.filter { it.isNotBlank() }?.mapIndexed { i, l ->
        val f = l.split("|").map { it.trim() }
        SongRow(i + 1L, f[0], f[1], "", f[2].toLong() * 1000, f[3], f.getOrNull(4))
    } ?: List(9) { SongRow(it + 1L, "Test song ${it + 1}", "Test artist", "", 150_000L + it * 7000, "FLAC") }

    private fun art(name: String?): ImageBitmap? = name?.let { demo?.resolve(it) }?.takeIf { it.exists() }?.let { BitmapFactory.decodeFile(it.path)?.asImageBitmap() }

    private val now = PlayerState(songs[0], true, 78_000, songs[0].lengthMs, "WAV, 48 kHz, 24 bit", FloatArray(400) { i ->
        val part = when (i * 70 / 400) { in 0..7 -> .35f; in 8..21 -> .6f; in 22..35 -> .95f; in 36..47 -> .62f; in 48..61 -> 1f; else -> .45f }
        val n = abs(sin(i * 12.9898) * 43758.5453 % 1).toFloat()
        part * (.55f + .45f * n)
    }, Rate.Like, shuffleOn = true, quote = Quotes.all[0])

    private fun shot(name: String, skin: Skin = DarkSkin, cover: (@Composable androidx.compose.foundation.layout.BoxScope.() -> Unit)? = null, content: @Composable () -> Unit) {
        assumeTrue(out != null)
        Armor.chip = false
        rule.setContent {
            CompositionLocalProvider(LocalArt provides { k, _ -> androidx.compose.runtime.remember(k) { art(k) } }) { ArmorFrame(glass = skin, now = true, cover = cover) { content() } }
        }
        File(out!!).mkdirs()
        rule.waitForIdle()
        val pic = rule.runOnUiThread {
            val v = rule.activity.window.decorView
            Bitmap.createBitmap(v.width, v.height, Bitmap.Config.ARGB_8888).also { v.draw(android.graphics.Canvas(it)) }
        }
        File(out, "$name.png").outputStream().use { pic.compress(Bitmap.CompressFormat.PNG, 100, it) }
    }

    private object P : PlayerActions
    private object L : LibraryActions
    private object E : EqActions

    private val iso = List(10) { 31.25 * 2.0.pow(it) }
    private val bands = listOf(
        BandView("Low shelf", "L+R", 60.0, 5f, .7f, BandColors[0]), BandView("Peak", "L+R", 180.0, -3f, 1.5f, BandColors[1]),
        BandView("Peak", "L+R", 900.0, -2f, 1.2f, BandColors[2]), BandView("Peak", "L+R", 3200.0, 3.5f, 1.8f, BandColors[3]),
        BandView("High shelf", "L+R", 10000.0, 4f, .7f, BandColors[4]),
    )
    // Pretend sound for the pictures only; the app itself draws the engine's own numbers.
    private val spectrum = FloatArray(64) { i -> (.75f - i * .0075f) * (.55f + .45f * abs(sin(i * 12.9898) * 43758.5453 % 1).toFloat()) }
    private fun bell(f: Double, f0: Double, g: Float, q: Double) = g / (1 + (q * 2 * ln(f / f0)).pow(2))
    private fun curve(b: List<BandView>) = FloatArray(200) { i ->
        val f = 20 * 1000.0.pow(i / 199.0)
        b.sumOf { x ->
            when (x.shape) {
                "Low shelf" -> x.gain / (1 + (f / x.freq).pow(2))
                "High shelf" -> x.gain / (1 + (x.freq / f).pow(2))
                else -> bell(f, x.freq, x.gain, x.width.toDouble())
            }
        }.toFloat()
    }
    private val db = listOf(6f, 5f, 3f, 0f, -2f, -3f, -1f, 2f, 4f, 5f)
    private val sliders = EqState(sliderHz = iso, sliderDb = db, preamp = -5f, preset = "My sound", output = "Sony WH-1000XM5", limiting = true, spectrum = spectrum,
        curve = curve(iso.zip(db) { f, g -> BandView("Peak", "", f, g * .8f, 1.4f, BandColors[0]) }))
    private val lib = LibraryState(groups = listOf("All Songs", "Albums", "Artists", "Folders", "Playlists", "Queue", "Genres", "Streams"), group = 0, count = songs.size, row = { songs[it] }, playingId = 1)

    @Test fun player() = shot("phone-1-player") { PlayerScreen(now, P) }
    // Drawing the visuals needs a graphics chip, so these pages show one of the small pictures for the menus in their place.
    private val view = VisualView(true, "glow-woods-4", "Glow Woods 4", true, 370, true)
    private object V : VisualActions
    private val still: @Composable (androidx.compose.ui.Modifier) -> Unit = { m ->
        val b = rule.activity.assets.open("visuals/thumbs/glow-woods.jpg").use(BitmapFactory::decodeStream).asImageBitmap()
        androidx.compose.foundation.Image(b, null, m, contentScale = androidx.compose.ui.layout.ContentScale.Crop)
    }
    private val keys: @Composable () -> Unit = { VisualKeys(view, V, false) }
    private val window: @Composable (androidx.compose.ui.Modifier) -> Unit = { m -> VisualWindow(view, V, m, still) }
    private val seen = now.copy(visuals = true, hasVisuals = true, moving = true)
    @Test fun visuals() = shot("phone-20-visuals") { PlayerScreen(seen, P, keys, window) }
    @Test fun visualsOff() = shot("phone-21-visuals-off") { EqScreen(sliders, E, now.copy(hasVisuals = true), P, {}) }
    @Test fun visualsEq() = shot("phone-22-visuals-eq") { EqScreen(sliders, E, seen, P, {}, keys, window) }
    @Test fun visualsBands() = shot("phone-28-visuals-bands") { EqScreen(sliders.copy(parametric = true, bands = bands, curve = curve(bands), limiting = false), E, seen, P, {}, keys, window) }
    // The same page where the phone keeps a bar with buttons, and on a small phone.
    @Test @Config(qualifiers = "w412dp-h837dp-xxhdpi") fun bandsTight() = shot("phone-29-bands-tight") { EqScreen(sliders.copy(parametric = true, bands = bands, curve = curve(bands), limiting = false), E, now.copy(hasVisuals = true), P, {}) }
    @Test @Config(qualifiers = "w412dp-h825dp-xxhdpi") fun bandsTighter() = shot("phone-32-bands-tighter") { EqScreen(sliders.copy(parametric = true, bands = bands, curve = curve(bands), limiting = false), E, now.copy(hasVisuals = true), P, {}) }
    @Test @Config(qualifiers = "w360dp-h640dp-xxhdpi") fun bandsSmall() = shot("phone-30-bands-small") { EqScreen(sliders.copy(parametric = true, bands = bands, curve = curve(bands), limiting = false), E, now.copy(hasVisuals = true), P, {}) }
    @Test @Config(qualifiers = "w412dp-h837dp-xxhdpi") fun visualsHis() = shot("phone-31-visuals-bands-tight") { EqScreen(sliders.copy(parametric = true, bands = bands, curve = curve(bands), limiting = false), E, seen, P, {}, keys, window) }
    @Test fun visualsFull() = shot("phone-23-visuals-full", cover = { VisualFull(view, V, still) }) {}
    @Test @Config(qualifiers = "w915dp-h412dp-land-xxhdpi") fun visualsWide() = shot("phone-24-visuals-sideways") { PlayerScreen(seen, P, keys, window) }
    @Test @Config(qualifiers = "w915dp-h412dp-land-xxhdpi") fun visualsWideEq() = shot("phone-25-visuals-sideways-eq") { EqScreen(sliders, E, seen, P, {}, keys, window) }
    @Test @Config(qualifiers = "w915dp-h412dp-land-xxhdpi") fun visualsWideFull() = shot("phone-26-visuals-sideways-full", cover = { VisualFull(view, V, still) }) {}
    @Test @Config(qualifiers = "w320dp-h568dp-xhdpi") fun visualsSmall() = shot("phone-27-visuals-small-eq") { EqScreen(sliders, E, seen, P, {}, keys, window) }
    @Test fun library() = shot("phone-2-library") { LibraryScreen(lib, L, now, P, {}) }
    @Test fun eqSliders() = shot("phone-3-eq") { EqScreen(sliders, E, now, P, {}) }
    @Test fun eqBands() = shot("phone-4-eq-bands") { EqScreen(sliders.copy(parametric = true, bands = bands, curve = curve(bands), limiting = false), E, now, P, {}) }
    private val many = List(60) { val c = "ABCDEFGHIJKLMNOPQRSTUVWXYZ"[it * 26 / 60]; GroupLine("$it", "$c album ${it + 1}", "12 songs", songs[it % songs.size].art) }
    @Test fun picking() = shot("phone-33-picking") { LibraryScreen(lib.copy(picking = true, picked = setOf(0, 2, 3)), L, now, P, {}) }
    @Test @Config(qualifiers = "w360dp-h640dp-xxhdpi") fun pickingSmall() = shot("phone-34-picking-small") { LibraryScreen(lib.copy(picking = true, picked = List(1284) { it }.toSet(), count = 1284, row = { songs[it % songs.size] }), L, now, P, {}) }
    @Test fun samePicksAfterAChange() {
        org.junit.Assert.assertEquals(setOf(0, 2), samePicks(longArrayOf(5, 6, 7, 8), longArrayOf(8, 5, 6), setOf(1, 2, 3)))
        org.junit.Assert.assertEquals(emptySet<Int>(), samePicks(longArrayOf(5, 5, 7), longArrayOf(5, 7), setOf(0)))
    }
    @Test fun covers() = shot("phone-13-covers") { LibraryScreen(lib.copy(group = 1, count = 0, lines = many, covers = true, letters = true), L, now, P, {}) }
    @Test fun letters() = shot("phone-14-letters") { LibraryScreen(lib.copy(group = 1, count = 0, lines = many, letters = true), L, now, P, {}) }
    @Test fun light() = shot("phone-5-light", LightSkin) { LibraryScreen(lib, L, now, P, {}) }
    @Test fun menu() = shot("phone-8-menu") { LibraryScreen(lib, L, now, P, {}); Overlay(Over.Menu(songs[0].title, songs[0].artist, listOf(Choice("Play next") {}, Choice("Add to the queue") {}, Choice("Songs shuffled", "Every song once", on = true) {}, Choice("Lists shuffled", on = false) {}, Choice("Delete from the phone", alarm = true) {}))) {} }
    @Test fun ask() = shot("phone-9-ask") { PlayerScreen(now, P); Overlay(Over.Ask("Save as", "My sound") { _, _ -> }) {} }
    @Test @Config(qualifiers = "w915dp-h412dp-land-xxhdpi") fun wideList() = shot("phone-10-sideways-list") { LibraryScreen(lib, L, now, P, {}) }
    @Test @Config(qualifiers = "w915dp-h412dp-land-xxhdpi") fun wideEq() = shot("phone-11-sideways-eq") { EqScreen(sliders, E, now, P, {}) }
    @Test @Config(qualifiers = "w800dp-h1280dp-xhdpi") fun tablet() = shot("tablet-12") { PlayerScreen(now, P) }
    @Test @Config(qualifiers = "w915dp-h412dp-land-xxhdpi") fun wide() = shot("phone-6-sideways") { PlayerScreen(now, P) }
    @Test @Config(qualifiers = "w320dp-h568dp-xhdpi") fun small() = shot("phone-7-small") { PlayerScreen(now, P) }
}
