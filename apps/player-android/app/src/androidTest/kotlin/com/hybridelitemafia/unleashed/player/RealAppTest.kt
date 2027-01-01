// HEM Unleashed. Copyright (C) 2026 Hybrid Elite Mafia. GPL-3.0-or-later.
package com.hybridelitemafia.unleashed.player

import kotlin.math.log10
import android.app.NotificationManager
import android.graphics.Bitmap
import android.os.Build
import android.media.browse.MediaBrowser
import android.media.session.MediaController
import android.media.session.PlaybackState
import androidx.compose.ui.semantics.SemanticsActions
import androidx.compose.ui.semantics.SemanticsProperties
import androidx.compose.ui.test.*
import androidx.compose.ui.test.junit4.createAndroidComposeRule
import androidx.test.ext.junit.runners.AndroidJUnit4
import androidx.test.platform.app.InstrumentationRegistry
import androidx.test.rule.GrantPermissionRule
import kotlinx.coroutines.runBlocking
import androidx.compose.ui.semantics.getOrNull
import org.junit.*
import org.junit.Assert.*
import org.junit.runner.RunWith
import org.junit.runners.MethodSorters
import java.io.File
import java.nio.ByteBuffer
import java.nio.ByteOrder
import kotlin.math.*

/** The real app on a real Android system: real files, the real engine and the phone's own sound driver. */
@RunWith(AndroidJUnit4::class)
@FixMethodOrder(MethodSorters.NAME_ASCENDING)
class RealAppTest {
    @get:Rule(order = 0) val allow: GrantPermissionRule = if (android.os.Build.VERSION.SDK_INT >= 33) GrantPermissionRule.grant(android.Manifest.permission.POST_NOTIFICATIONS) else GrantPermissionRule.grant()
    // This dispatcher only runs work when the clock moves, on the main thread. The usual one ran it on whatever thread had just finished reading.
    @OptIn(ExperimentalTestApi::class, kotlinx.coroutines.ExperimentalCoroutinesApi::class)
    @get:Rule(order = 1) val rule = createAndroidComposeRule<MainActivity>(kotlinx.coroutines.test.StandardTestDispatcher())
    private val app get() = InstrumentationRegistry.getInstrumentation().targetContext

    // The screen redraws itself all the time while music plays, so nothing here may wait for it to go quiet.
    private fun until(what: String, ms: Long = 20_000, f: () -> Boolean) {
        val end = System.currentTimeMillis() + ms
        while (!f()) {
            if (System.currentTimeMillis() > end) { shot("failed"); fail("Waited too long: $what. Now: ${Core.now.play} ${Core.now.positionMs} ${Core.song?.title} message=${Core.message} broken=${Core.broken} on the screen: ${words()}") }
            Thread.sleep(30)
            rule.mainClock.advanceTimeBy(48)  // the test holds the screen's clock, so move it along with the real one
        }
    }
    /** Everything the app says it shows, for when a test fails. */
    private fun words() = runCatching { rule.onAllNodes(SemanticsMatcher("any") { true }).fetchSemanticsNodes().flatMap { n -> (n.config.getOrNull(androidx.compose.ui.semantics.SemanticsProperties.Text) ?: emptyList()).map { it.text } }.distinct().joinToString(" | ").take(900) }.getOrElse { "$it" }
    private fun tap(label: String, description: Boolean = false) {
        step("tap $label")
        val m = if (description) hasContentDescription(label) else hasText(label)
        until("something to tap: $label") { rule.onAllNodes(m and hasClickAction()).fetchSemanticsNodes().isNotEmpty() }
        rule.runOnUiThread { Core.message = null } // a pop-up message could lie over it
        repeat(4) { rule.mainClock.advanceTimeBy(48); Thread.sleep(20) } // let it settle into its place first
        try { rule.onAllNodes(m and hasClickAction()).onFirst().performClick() } catch (e: AssertionError) {
            // It went away in that moment, as the bottom row does while the keyboard moves: wait for it once more.
            until("something to tap again: $label") { rule.onAllNodes(m and hasClickAction()).fetchSemanticsNodes().isNotEmpty() }
            rule.onAllNodes(m and hasClickAction()).onFirst().performClick()
        }
    }
    /** Waits for the page's list first: a page that is just opening does not have one yet. */
    private fun scrollTo(m: SemanticsMatcher) {
        until("a list to scroll") { rule.onAllNodes(hasScrollToNodeAction()).fetchSemanticsNodes().size == 1 }
        repeat(4) { rule.mainClock.advanceTimeBy(48); Thread.sleep(20) }
        rule.onNode(hasScrollToNodeAction()).performScrollToNode(m)
    }
    /** Goes back, and waits until what was open is gone. */
    private fun back(gone: String) {
        repeat(6) { rule.mainClock.advanceTimeBy(48); Thread.sleep(30) } // a pop-up that is just leaving would take the press
        step("back from $gone")
        rule.runOnUiThread { rule.activity.onBackPressedDispatcher.onBackPressed() }
        until("$gone to close") { rule.onAllNodes(hasText(gone)).fetchSemanticsNodes().isEmpty() }
    }
    private fun step(what: String) { android.util.Log.i("HEMSTEP", what) }
    private fun sees(text: String) = until("the words \"$text\"") { rule.onAllNodesWithText(text, substring = true).fetchSemanticsNodes().isNotEmpty() }
    private fun shot(name: String) {
        step("picture $name")
        repeat(12) { rule.mainClock.advanceTimeBy(48); Thread.sleep(25) } // let the finished screen reach the glass
        if (Build.VERSION.SDK_INT >= 37 && Build.HARDWARE == "ranchu") return // a virtual Android 17 crashes when its screen is read
        val b = InstrumentationRegistry.getInstrumentation().uiAutomation.takeScreenshot() ?: return
        File(app.getExternalFilesDir(null), "$name.png").outputStream().use { b.compress(Bitmap.CompressFormat.PNG, 100, it) }
    }
    private fun wav(f: File, seconds: Int, hz: Double, title: String, artist: String) {
        val n = seconds * 44100
        fun tag(id: String, v: String): ByteArray { val t = (v + "\u0000").toByteArray().let { if (it.size % 2 == 1) it + 0 else it }; return id.toByteArray() + ByteBuffer.allocate(4).order(ByteOrder.LITTLE_ENDIAN).putInt(t.size).array() + t }
        val info = "INFO".toByteArray() + tag("INAM", title) + tag("IART", artist) + tag("IPRD", "Test album")
        val b = ByteBuffer.allocate(44 + n * 2 + 8 + info.size).order(ByteOrder.LITTLE_ENDIAN)
        b.put("RIFF".toByteArray()).putInt(b.capacity() - 8).put("WAVEfmt ".toByteArray()).putInt(16).putShort(1).putShort(1).putInt(44100).putInt(88200).putShort(2).putShort(16).put("data".toByteArray()).putInt(n * 2)
        for (i in 0 until n) b.putShort((sin(2 * PI * hz * i / 44100) * 9000).toInt().toShort())
        b.put("LIST".toByteArray()).putInt(info.size).put(info)
        f.writeBytes(b.array())
    }

    @Before fun music() {
        until("the player to open") { Core.ready }
        if (Core.get("tips.seen").isEmpty() && Core.on("look.tips")) { // the very first start explains itself
            sees("Your music: Menu, then Music folders.")
            tap("Got it"); tap("Library"); sees("Sorting, big covers"); tap("No more tips"); until("no more tips") { Core.opt("look.tips") == "0" }
            tap("EQ"); repeat(20) { rule.mainClock.advanceTimeBy(48) }; assertTrue(rule.onAllNodesWithText("Got it").fetchSemanticsNodes().isEmpty())
            for (i in 1..4) { rule.runOnUiThread { if (rule.activity.onBackPressedDispatcher.hasEnabledCallbacks()) rule.activity.onBackPressedDispatcher.onBackPressed() }; rule.waitForIdle() }
        }
        val dir = File(app.filesDir, "music")
        if (dir.exists()) return
        dir.mkdirs()
        wav(File(dir, "1.wav"), 20, 440.0, "First 🎵 tone", "Tester")
        wav(File(dir, "2.wav"), 20, 660.0, "Second tone", "Tester")
        wav(File(dir, "3.wav"), 20, 880.0, "Third tone", "Someone")
        File(dir, "1.lrc").writeText("[00:00.00]Line one\n[00:02.00]Line two\n")
        runBlocking { Core.io { Native.ask(Do.SetOption, Pack().s("lib.shortest").s("0")) } } // these are 20 seconds long
        rule.runOnUiThread { Core.setRoots(listOf(dir.path)) }
        until("the scan to find three songs") { runBlocking { Core.io { Core.ids(ListRef()).size } } == 3 && Core.scanning == null }
    }

    @Test fun a_plays_from_the_list_and_the_buttons_work() {
        tap("Library")
        sees("First 🎵 tone")
        shot("1-library")
        tap("First 🎵 tone")
        until("sound") { Core.now.play == Play.Playing && Core.now.positionMs > 1500 }
        assertEquals("First 🎵 tone", Core.song?.title)
        assertTrue("runs dry ${Core.now.gaps}", Core.now.gaps < 50)
        assertTrue(Core.now.driver.isNotEmpty() && Core.now.deviceRate > 0)
        println("driver ${Core.now.driver}, ${Core.now.deviceRate} Hz, ${Core.now.deviceFormat}, gaps ${Core.now.gaps}, delay ${Core.now.latencySec}")
        tap("Pause", true)
        until("pause") { Core.now.play == Play.Paused }
        val at = Core.now.positionMs
        Thread.sleep(700)
        rule.mainClock.advanceTimeBy(500)
        assertTrue("moved while paused", abs(Core.now.positionMs - at) < 500)
        tap("Play", true)
        until("play again") { Core.now.play == Play.Playing }
        tap("Next song", true)
        until("the next song") { Core.now.song != 0L && Core.song?.title == "Second tone" && Core.now.positionMs > 300 }
        rule.onAllNodesWithText("Second tone").onLast().performClick()
        until("the song's shape") { Core.shape != null }
        until("the message to go away") { Core.message == null }
        shot("2-player")
        rule.runOnUiThread { Core.seek(15_000) }
        until("the seek") { Core.now.positionMs in 15_000..17_500 }
        until("the third song by itself", 15_000) { Core.song?.title == "Third tone" }
    }

    @Test fun b_the_phone_knows_what_is_playing() {
        rule.runOnUiThread { Core.playList(ListRef()) }
        until("sound") { Core.now.play == Play.Playing }
        val nm = app.getSystemService(NotificationManager::class.java)
        until("the notification") { nm.activeNotifications.any { it.notification.extras.getCharSequence("android.title")?.toString() == Core.song?.title } }
        val token = nm.activeNotifications.first().notification.extras.get("android.mediaSession") as android.media.session.MediaSession.Token
        val c = MediaController(app, token)
        until("the lock screen state") { c.playbackState?.state == PlaybackState.STATE_PLAYING && c.metadata?.description?.title.toString() == Core.song?.title }
        c.transportControls.pause()
        until("pause from outside") { Core.now.play == Play.Paused }
        c.transportControls.play()
        until("play from outside") { Core.now.play == Play.Playing }
        val was = Core.now.song
        c.transportControls.skipToNext()
        until("next from outside") { Core.now.song != was && Core.now.play == Play.Playing }
        // A separate equalizer app can find our sound, and take hold of it.
        if (android.os.Build.VERSION.SDK_INT >= 28) {
            var found = 0; var from: String? = null
            val ear = object : android.content.BroadcastReceiver() { override fun onReceive(x: android.content.Context, i: android.content.Intent) {
                found = i.getIntExtra(android.media.audiofx.AudioEffect.EXTRA_AUDIO_SESSION, 0); from = i.getStringExtra(android.media.audiofx.AudioEffect.EXTRA_PACKAGE_NAME) } }
            androidx.core.content.ContextCompat.registerReceiver(app, ear, android.content.IntentFilter(android.media.audiofx.AudioEffect.ACTION_OPEN_AUDIO_EFFECT_CONTROL_SESSION), androidx.core.content.ContextCompat.RECEIVER_EXPORTED)
            app.sendBroadcast(android.content.Intent(PlayerService.WHO))
            until("the player to say which sound is its own") { found > 0 }
            app.unregisterReceiver(ear)
            assertEquals(app.packageName, from)
            assertEquals(found, Native.ask(Do.Session, Pack().i(0)).i())
            val eq = android.media.audiofx.Equalizer(0, found)
            try { assertEquals(0, eq.setEnabled(true)); assertTrue(eq.hasControl()) } finally { eq.release() }
        }
        // The music must go on when the app leaves the screen.
        fun shown() = rule.activity.lifecycle.currentState
        InstrumentationRegistry.getInstrumentation().uiAutomation.performGlobalAction(android.accessibilityservice.AccessibilityService.GLOBAL_ACTION_HOME)
        until("the home screen") { shown() == androidx.lifecycle.Lifecycle.State.CREATED }
        val a = Native.ask(Do.Now).let { Now(it, true) }
        Thread.sleep(1500)
        val b = Native.ask(Do.Now).let { Now(it, true) }
        assertTrue("stopped in the background: ${a.positionMs} to ${b.positionMs}", b.play == Play.Playing && (b.positionMs - a.positionMs > 800 || b.song != a.song))
        assertEquals("the app stayed away", androidx.lifecycle.Lifecycle.State.CREATED, shown())
        app.startActivity(Core.open(app).addFlags(android.content.Intent.FLAG_ACTIVITY_NEW_TASK))
        until("the app again") { shown() == androidx.lifecycle.Lifecycle.State.RESUMED }
        rule.runOnUiThread { Core.pause() }
    }

    @Test fun c_equalizer_settings_and_lists() {
        rule.runOnUiThread { Core.playList(ListRef()) }
        until("sound") { Core.now.play == Play.Playing }
        tap("EQ")
        sees("Preamp")
        until("the live spectrum") { Native.ask(Do.Meters, Pack().i(64)).run { f() } > -40 }
        tap("Tone"); sees("Compressor"); rule.mainClock.advanceTimeBy(500); Thread.sleep(300); shot("4-tone")
        tap("Reverb"); sees("Pre-delay")
        rule.onAllNodesWithText("EQ").onFirst().performClick()
        val before = Tone(Native.ask(Do.Knobs)).on(K.Limiter)
        tap("Limit")
        until("the limiter switch") { Tone(Native.ask(Do.Knobs)).on(K.Limiter) != before }
        tap("Limit")
        shot("3-eq")
        tap("Menu"); tap("Fades and gaps"); sees("Crossfade length"); shot("5-settings")
        tap("Fade on play and pause")
        until("the setting") { Native.ask(Do.Option, Pack().s("fade.pause")).s() == "0" }
        tap("Fade on play and pause")
        until("the setting back") { Native.ask(Do.Option, Pack().s("fade.pause")).s() == "1" }
        tap("Search")
        rule.onNode(hasSetTextAction()).performTextInput("someone")
        sees("Third tone")
        hideKeys()
        tap("Library"); tap("Artists"); sees("Someone"); tap("Tester"); sees("Second tone")
        rule.runOnUiThread { Core.pause() }
    }

    @Test fun d_playlists_and_queue() {
        val ids = runBlocking { Core.io { Core.ids(ListRef()).toList() } }
        val list = Native.ask(Do.NewPlaylist, Pack().s("Mix 🎧")).l()
        Native.ask(Do.AddTo, Pack().l(list).ls(ids + ids.first()))
        assertEquals(4, Core.items(list).size)
        assertEquals("Mix 🎧", Core.groups(Kind.Playlist).single().title)
        assertEquals(1, Native.ask(Do.NoDoubles, Pack().l(list)).i())
        assertTrue(Native.ask(Do.Export, Pack().l(list)).s().contains("Second tone"))
        assertEquals(2, Core.lyrics(runBlocking { Core.io { Core.songs(ids).first { it.name == "1.wav" }.id } }).lines.size)
        rule.runOnUiThread { Core.enqueue(ids.take(2), false) }
        until("two in the queue") { Core.items(1).size == 2 }
        Native.ask(Do.DropPlaylist, Pack().l(list))
        Native.ask(Do.RemoveItems, Pack().l(1).list(listOf(0, 1)))
        until("an empty queue") { Core.items(1).isEmpty() }
        try { Native.ask(Do.NewPlaylist, Pack().s("")); fail("a playlist without a name") } catch (_: PlayerProblem) {}
    }

    @Test fun e_presets_follow_the_song_and_the_phone_page_works() {
        val songs = runBlocking { Core.io { Core.songs(Core.ids(ListRef()).toList()) } }
        fun preamp() = Tone(Native.ask(Do.Knobs))[K.Preamp]
        Native.ask(Do.Turn, Pack().i(K.Preamp.ordinal).d(-4.0).i(0))
        assertTrue(Native.ask(Do.SavePreset, Pack().s("Mine")).flag())
        Native.ask(Do.Turn, Pack().i(K.Preamp.ordinal).d(0.0).i(0))
        Native.ask(Do.Assign, Pack().i(0).s(songs[1].uri).s("Mine"))
        rule.runOnUiThread { Core.playList(ListRef(), songs[1].id) }
        until("the song's own preset") { preamp() == -4.0 }
        rule.runOnUiThread { Core.next() }
        until("the sound from before") { preamp() == 0.0 }
        val file = Native.ask(Do.ExportPresets, Pack().s("")).raw()
        assertEquals(listOf("Mine 2"), Native.ask(Do.ImportPresets, Pack().s("x").b(file)).list { s() })
        assertTrue("no output device", Core.device.id.isNotEmpty())
        // Like, from the lock screen's extra button.
        val nm = app.getSystemService(NotificationManager::class.java)
        until("the notification") { nm.activeNotifications.isNotEmpty() }
        val c = MediaController(app, nm.activeNotifications.first().notification.extras.get("android.mediaSession") as android.media.session.MediaSession.Token)
        until("the like button") { c.playbackState?.customActions?.any { it.name == "Like" } == true }
        // The sound changes a moment before the screen hears of it, so ask the engine itself.
        until("the song on the screen to be the one playing") { val now = Now(Native.ask(Do.Now), true).song; now != songs[1].id && Core.now.song == now && Core.song?.id == now }
        val id = Core.now.song
        c.transportControls.sendCustomAction("2", null)
        until("the like") { runBlocking { Core.io { Core.songs(listOf(id)).first().liked } } == 1 }
        // One, two and three presses on a headphone wire.
        fun press(n: Int) = repeat(n) { for (a in 0..1) c.dispatchMediaButtonEvent(android.view.KeyEvent(a, android.view.KeyEvent.KEYCODE_HEADSETHOOK)) }
        press(1); until("one press pauses") { Core.now.play == Play.Paused }
        press(1); until("one press plays") { Core.now.play == Play.Playing }
        val was = Core.now.song
        press(2); until("two presses: next") { Core.now.song != was && Core.now.song != 0L }
        press(3); until("three presses: back") { Core.now.song == was }
        assertEquals(listOf("three", "two", "one"), Buttons.lines().take(3).map { it.second.substringAfter(": ").substringBefore(' ') })
        // Buttons that are turned off do nothing, and the history says so.
        rule.runOnUiThread { Core.setSetting("phone.buttons", "0") }; until("buttons off") { Core.opt("phone.buttons") == "0" }
        press(1); until("the history") { Buttons.lines().first().second.contains("the setting is off") }; Thread.sleep(500); assertEquals(Play.Playing, Core.now.play)
        rule.runOnUiThread { Core.setSetting("phone.buttons", "1"); Core.setSetting("phone.zero", "1") }; until("the settings") { Core.opt("phone.zero") == "1" && Core.opt("phone.buttons") == "1" }
        val sound = app.getSystemService(android.media.AudioManager::class.java)!!; val level = maxOf(1, sound.getStreamVolume(3))
        sound.setStreamVolume(3, level, 0); sound.setStreamVolume(3, 0, 0); until("volume 0 pauses") { Core.now.play == Play.Paused }
        sound.setStreamVolume(3, level, 0); rule.runOnUiThread { Core.setSetting("phone.zero", "0"); Core.opened() }; Thread.sleep(700); assertEquals("opening the app plays only when asked to", Play.Paused, Core.now.play)
        rule.runOnUiThread { Core.setSetting("phone.open", "1") }; until("the setting") { Core.opt("phone.open") == "1" }
        rule.runOnUiThread { Core.opened() }; until("playing again") { Core.now.play == Play.Playing }; rule.runOnUiThread { Core.setSetting("phone.open", "0") }
        // The widget really draws, in every shape.
        rule.runOnUiThread { for (l in listOf(R.layout.widget_row, R.layout.widget_tall, R.layout.widget_small, R.layout.widget_wide, R.layout.widget_cover)) {
            val v = HemWidget.view(app, l, null).apply(app, android.widget.FrameLayout(app))
            assertEquals(Core.song?.title, v.findViewById<android.widget.TextView>(R.id.w_title).text.toString())
        } }
        for ((k, v) in listOf("look.rate" to "1", "look.count" to "1", "look.color" to "1", "list.size" to "2", "list.number" to "1")) rule.runOnUiThread { Core.setSetting(k, v) }
        rule.runOnUiThread { Core.setSetting("look.size", "120") }
        sees(" of 3"); rule.mainClock.advanceTimeBy(500); shot("6-player-options")
        tap("Library"); sees("Second tone"); rule.mainClock.advanceTimeBy(500); shot("7-big-lines")
        for ((k, v) in listOf("look.rate" to "0", "look.count" to "0", "look.color" to "0", "list.size" to "1", "list.number" to "0", "look.size" to "100")) rule.runOnUiThread { Core.setSetting(k, v) }
        rule.runOnUiThread { Core.pause() }
    }

    private fun hideKeys() = rule.runOnUiThread { androidx.core.view.WindowCompat.getInsetsController(rule.activity.window, rule.activity.window.decorView).hide(androidx.core.view.WindowInsetsCompat.Type.ime()) }

    @Test fun e2_bookmarks_letters_searches_and_backup() {
        val songs = runBlocking { Core.io { Core.songs(Core.ids(ListRef()).toList()) } }
        fun first(c: Char) = Native.ask(Do.PlaceOf, Pack().s(ListRef(sort = Sort.Title).text()).i(c.code)).i()
        assertEquals(0, first('A')); assertEquals(songs.size, first('Z'))
        val s = songs.first { it.name == "2.wav" }
        Native.ask(Do.Bookmark, Pack().l(s.id).l(7000).s("The good part").l(1_700_000_000))
        rule.runOnUiThread { Core.changed() }
        // The list of bookmarks plays from the marked place.
        tap("Library"); tap("Folders and list options", true); tap("More lists"); tap("Bookmarks"); sees("The good part"); rule.mainClock.advanceTimeBy(500); shot("11-bookmarks")
        val tapped = System.currentTimeMillis(); tap("The good part")
        // Ask the engine itself, however slow the phone is: playing from the start could never be this far already.
        until("the marked place") { val n = Now(Native.ask(Do.Now), true); n.song == s.id && n.play == Play.Playing && n.positionMs >= 7000 && n.positionMs - (System.currentTimeMillis() - tapped) > 1000 }
        rule.runOnUiThread { Core.pause() }
        // Which lists have a button.
        tap("Library"); rule.runOnUiThread { rule.activity.onBackPressedDispatcher.onBackPressed() }
        tap("Library"); tap("Folders and list options", true); tap("More lists"); tap("Choose the buttons"); tap("Genres"); tap("Streams"); rule.mainClock.advanceTimeBy(500); shot("12-buttons")
        rule.runOnUiThread { rule.activity.onBackPressedDispatcher.onBackPressed() }
        // Albums as big covers.
        tap("Albums"); tap("Folders and list options", true); tap("Big covers"); until("big covers") { Core.get("covers.Album") == "1" }; sees("Test album"); rule.mainClock.advanceTimeBy(500); shot("13-covers")
        // A search is remembered once something was chosen from it.
        tap("Search"); rule.onNode(hasSetTextAction()).performTextReplacement("second"); sees("Second tone"); tap("Play all"); hideKeys()
        until("the search in the list") { Core.get("search.last").contains("second") }
        // What a search looks through.
        fun hits(q: String) = runBlocking { Core.io { Core.ids(ListRef(search = q)).size } }
        assertTrue(hits("tester") > 0)
        rule.runOnUiThread { Core.setSetting("search.titles", "1") }
        until("titles only") { hits("tester") == 0 && hits("second") == 1 }
        rule.runOnUiThread { Core.setSetting("search.titles", "0") }
        // Everything out to a file, changed, and back.
        val file = java.io.File(app.cacheDir, "test.hembackup").also { it.delete(); it.createNewFile() }
        rule.runOnUiThread { Core.setSetting("fade.cross", "7000"); rule.activity.writeBackup(android.net.Uri.fromFile(file), 127) }
        until("the backup") { Core.message == "Backup saved" && file.length() > 1000 }
        rule.runOnUiThread { Core.setSetting("fade.cross", "3000") }
        until("the change") { Core.opt("fade.cross") == "3000" }
        Native.ask(Do.Bookmarks).list { val id = l(); l(); l(); l(); s(); id }.forEach { Native.ask(Do.DropBookmark, Pack().l(it)) }
        rule.runOnUiThread { rule.activity.readBackup(android.net.Uri.fromFile(file), 127) }
        until("the setting to come back") { Core.opt("fade.cross") == "7000" }
        until("the bookmark to come back") { Native.ask(Do.Bookmarks).list { l(); l(); l(); l(); s() } == listOf("The good part") }
        tap("Menu"); scrollTo(hasText("Backup")); tap("Backup"); sees("Save a backup"); rule.mainClock.advanceTimeBy(500); shot("14-backup")
        rule.runOnUiThread { Core.set("lists.shown", ""); Core.pause() }
    }

    @Test fun e3_player_buttons_artists_and_widgets() {
        rule.runOnUiThread { Core.playList(ListRef()) }
        until("sound") { Core.now.play == Play.Playing }
        // An artist's albums stand above the songs.
        val artist = Core.groups(Kind.Artist, "Tester").single()
        assertEquals(listOf("Test album"), Core.albumsOf(Kind.Artist, artist.key).map { it.title })
        tap("Library"); tap("Artists"); tap("Tester"); sees("Test album"); sees("Second tone"); rule.mainClock.advanceTimeBy(500); shot("15-artist")
        // Other buttons on the player, and they work.
        tap("Menu"); scrollTo(hasText("Buttons on the player")); tap("Buttons on the player")
        rule.runOnUiThread { Core.message = null } // it would lie over the lowest rows
        tap("Sleep"); tap("Shuffle"); tap("Lyrics"); tap("Queue")
        scrollTo(hasText("Speed")); tap("Speed")
        until("four buttons") { Core.get("player.keys") == "repeat,lyrics,queue,speed" }
        for (i in 1..9) { // back to the player, one screen at a time
            var more = false
            rule.runOnUiThread { more = rule.activity.onBackPressedDispatcher.hasEnabledCallbacks(); if (more) rule.activity.onBackPressedDispatcher.onBackPressed() }
            rule.waitForIdle()
            if (!more) break
        }
        tap("Speed"); tap("1.25 times")
        until("the speed") { Core.opt("play.tempo") == "125" }
        sees("1.25 x"); rule.mainClock.advanceTimeBy(500); shot("16-buttons")
        rule.runOnUiThread { Core.setSetting("play.tempo", "100") }
        // Lyrics a tenth of a second later.
        val one = runBlocking { Core.io { Core.songs(Core.ids(ListRef()).toList()).first { it.name == "1.wav" } } }
        rule.runOnUiThread { Core.playList(ListRef(), one.id) }
        until("the song with lyrics") { Core.song?.id == one.id }
        tap("Lyrics"); tap("Options"); tap("A touch later")
        until("the new timing") { Core.get("lyrics.${one.id}") == "100" }
        sees("0.1 s later"); shot("17-lyrics")
        rule.runOnUiThread { rule.activity.onBackPressedDispatcher.onBackPressed() } // closes the pop-up
        until("the pop-up to close") { rule.onAllNodesWithText("A touch later").fetchSemanticsNodes().isEmpty() }
        rule.runOnUiThread { Core.set("lyrics.${one.id}", "0") }
        // The notification's extra buttons can go to the next artist and back.
        rule.runOnUiThread { Core.setSetting("note.one", "9"); Core.setSetting("note.two", "8"); Core.playList(ListRef(Kind.Artist, artist.key)) }
        val nm = app.getSystemService(NotificationManager::class.java)
        until("the notification") { nm.activeNotifications.isNotEmpty() }
        val c = MediaController(app, nm.activeNotifications.first().notification.extras.get("android.mediaSession") as android.media.session.MediaSession.Token)
        until("both buttons") { c.playbackState?.customActions?.map { it.name.toString() } == listOf("Next album or folder", "Previous album or folder") }
        val before = Core.song?.artist
        c.transportControls.sendCustomAction("9", null); until("the next artist") { Core.song?.artist != before }
        c.transportControls.sendCustomAction("8", null); until("the artist before") { Core.song?.artist == before }
        rule.runOnUiThread { Core.setSetting("note.one", "2"); Core.setSetting("note.two", "1") }
        // A home screen icon carries its list, and opening it plays that list.
        val someone = Core.groups(Kind.Artist, "Someone").single()
        val icon = rule.activity.shortcutFor("Someone", ListRef(Kind.Artist, someone.key))
        rule.runOnUiThread { app.startActivity(android.content.Intent(icon.intent!!).addFlags(android.content.Intent.FLAG_ACTIVITY_NEW_TASK)) }
        until("the shortcut's list") { Core.song?.artist == "Someone" && Core.now.play == Play.Playing }
        // The table of play counts.
        val table = File(app.cacheDir, "stats.csv").also { it.createNewFile() }
        rule.runOnUiThread { Core.message = null; rule.activity.writeStats(android.net.Uri.fromFile(table)) }
        until("the table") { Core.message == "Saved" }
        assertEquals(1 + Core.ids(ListRef()).size, table.readLines().count { it.isNotEmpty() }); assertTrue(table.readText().contains("Second tone,Tester,Test album,"))
        // A cover from the web, out of a small server that is busy at first, sends the picture elsewhere, and has none for the second album.
        val art = java.io.ByteArrayOutputStream().also { Bitmap.createBitmap(500, 500, Bitmap.Config.ARGB_8888).apply { eraseColor(android.graphics.Color.rgb(200, 40, 90)) }.compress(Bitmap.CompressFormat.JPEG, 90, it) }.toByteArray()
        val asked = java.util.Collections.synchronizedList(ArrayList<String>())
        val server = java.net.ServerSocket(0, 20, java.net.InetAddress.getByName("127.0.0.1"))
        Thread { try { while (true) server.accept().use { c ->
            val r = c.getInputStream().bufferedReader(); val path = r.readLine()?.split(' ')?.getOrNull(1) ?: ""; while (!r.readLine().isNullOrEmpty()) { /* the headers */ }
            asked += path
            fun say(code: String, body: ByteArray, more: String = "") = c.getOutputStream().run { write("HTTP/1.1 $code\r\nContent-Length: ${body.size}\r\n${more}Connection: close\r\n\r\n".toByteArray()); write(body); flush() }
            when {
                path.startsWith("/find") && asked.size == 1 -> say("503 Busy", ByteArray(0))
                path.startsWith("/find") -> say("200 OK", """{"release-groups":[{"id":"aa","title":"Test album","first-release-date":"1999-01-02","artist-credit":[{"name":"Tester","joinphrase":" & "},{"name":"Co"}]},{"id":"bb","title":"Bare album"}]}""".toByteArray())
                path.startsWith("/art/aa/") -> say("307 Elsewhere", ByteArray(0), "Location: /moved.jpg\r\n")
                path == "/moved.jpg" -> say("200 OK", art)
                else -> say("404 None", ByteArray(0))
            }
        } } catch (_: java.io.IOException) {} }.start()
        val real = CoverFinder.albums to CoverFinder.pictures
        CoverFinder.albums = "http://127.0.0.1:${server.localPort}/find"; CoverFinder.pictures = "http://127.0.0.1:${server.localPort}/art"; CoverFinder.restMs = 50
        rule.runOnUiThread { Core.playList(ListRef(), one.id) }
        until("the song to get a cover") { Core.song?.id == one.id }
        tap("Library"); tap("All Songs"); tap("Menu for First 🎵 tone", true); tap("Change the song's details")
        scrollTo(hasText("Look for a cover on the web")); tap("Look for a cover on the web")
        assertTrue("asked before the button", asked.isEmpty()); tap("Look"); sees("Tester & Co, 1999"); sees("None"); shot("19-find-cover")
        assertTrue(asked[0].contains("Test+album") && asked[0].contains("Tester")); tap("Tester & Co, 1999")
        until("the picture to be taken") { rule.onAllNodesWithContentDescription("New cover").fetchSemanticsNodes().isNotEmpty() }
        tap("Save"); until("the cover in the file") { File(one.uri).readBytes().let { f -> f.size > art.size && String(f, Charsets.ISO_8859_1).contains(String(art, Charsets.ISO_8859_1)) } }
        server.close(); CoverFinder.albums = real.first; CoverFinder.pictures = real.second
        // A setting found by its words, and changed right there.
        rule.runOnUiThread { Core.message = null }
        tap("Menu"); tap("Find"); rule.onNode(hasSetTextAction()).performTextReplacement("headphones out"); sees("Pause when headphones come out"); hideKeys(); shot("18-find-setting")
        // Once its page was opened, those words are offered again, and can be forgotten.
        rule.onAllNodes(hasText("Open this page") and hasClickAction()).onFirst().performClick(); until("the page") { rule.onAllNodes(hasSetTextAction()).fetchSemanticsNodes().isEmpty() }
        rule.runOnUiThread { rule.activity.onBackPressedDispatcher.onBackPressed() }; until("the search again") { rule.onAllNodes(hasSetTextAction()).fetchSemanticsNodes().isNotEmpty() }
        rule.onNode(hasSetTextAction()).performTextReplacement(""); val again = hasText("headphones out") and hasClickAction() and hasSetTextAction().not()
        until("the old search") { rule.onAllNodes(again).fetchSemanticsNodes().isNotEmpty() }; rule.onNode(again).performClick(); sees("Pause when headphones come out")
        rule.onNode(hasSetTextAction()).performTextReplacement(""); tap("Forget these searches"); until("nothing kept") { Core.get("find.last").isEmpty() }
        rule.onNode(hasSetTextAction()).performTextReplacement("headphones out"); sees("Pause when headphones come out"); hideKeys()
        val was = Core.opt("phone.unplug")
        tap("Pause when headphones come out"); until("the found setting") { Core.opt("phone.unplug") != was }
        rule.runOnUiThread { Core.setSetting("phone.unplug", was) }
        // The volume pop-up turns the phone, and asks before a big jump.
        val sound = app.getSystemService(android.media.AudioManager::class.java)!!; val most = sound.getStreamMaxVolume(3)
        fun loud() = Math.round(sound.getStreamVolume(3) * 100f / most)
        val level = sound.getStreamVolume(3)
        sound.setStreamVolume(3, Math.round(most * .2f), 0)
        rule.runOnUiThread { rule.activity.onBackPressedDispatcher.onBackPressed() } // from the search back to the menu
        scrollTo(hasText("Volume")); tap("Volume"); shot("22-volume")
        tap("30%"); until("30 percent") { loud() in 27..34 }
        tap("100%"); sees("big jump"); assertTrue(loud() in 27..34); tap("Turn it up"); until("all of it") { loud() == 100 }
        sound.setStreamVolume(3, level, 0)
        // Hearts in place of thumbs.
        rule.runOnUiThread { Core.setSetting("look.rate", "3"); Core.pause() }
        until("hearts") { Core.opt("look.rate") == "3" }
        for (i in 1..4) { rule.runOnUiThread { if (rule.activity.onBackPressedDispatcher.hasEnabledCallbacks()) rule.activity.onBackPressedDispatcher.onBackPressed() }; rule.waitForIdle() }
        tap("Like", true); until("the like") { Core.song?.liked == 1 }; shot("23-hearts"); tap("Like", true); until("no like") { Core.song?.liked == 0 }
        rule.runOnUiThread { Core.setSetting("look.rate", "0") }
        // The widget's words and side buttons follow the settings.
        rule.runOnUiThread { Core.setSetting("widget.keys", "2"); Core.setSetting("widget.artist", "0"); Core.setSetting("widget.letters", "3"); Core.setSetting("widget.corner", "2") }
        until("the settings") { Core.opt("widget.keys") == "2" && Core.opt("widget.artist") == "0" && Core.opt("widget.corner") == "2" }
        rule.runOnUiThread {
            val v = HemWidget.view(app, R.layout.widget_row, null).apply(app, android.widget.FrameLayout(app))
            assertEquals("Forward 10 seconds", v.findViewById<android.view.View>(R.id.w_next).contentDescription)
            assertEquals(android.view.View.GONE, v.findViewById<android.view.View>(R.id.w_artist).visibility)
            val words = v.findViewById<android.widget.TextView>(R.id.w_title).text as android.text.Spanned
            assertEquals("monospace", words.getSpans(0, words.length, android.text.style.TypefaceSpan::class.java).single().family)
            Core.setSetting("widget.keys", "0"); Core.setSetting("widget.artist", "1")
            // Pictures of the shapes, drawn by the phone itself.
            val art = Bitmap.createBitmap(300, 300, Bitmap.Config.ARGB_8888).apply { for (y in 0 until 300) for (x in 0 until 300) setPixel(x, y, android.graphics.Color.rgb(x * 255 / 300, 90, y * 255 / 300)) }
            val d = app.resources.displayMetrics.density
            for ((name, layout, w, h) in listOf(listOf("row", R.layout.widget_row, 320, 70), listOf("wide", R.layout.widget_wide, 320, 120), listOf("tall", R.layout.widget_tall, 220, 280), listOf("cover", R.layout.widget_cover, 260, 280))) {
                val box = android.widget.FrameLayout(app)
                val shape = HemWidget.view(app, layout as Int, art).apply(app, box)
                val pw = ((w as Int) * d).toInt(); val ph = ((h as Int) * d).toInt()
                shape.measure(android.view.View.MeasureSpec.makeMeasureSpec(pw, android.view.View.MeasureSpec.EXACTLY), android.view.View.MeasureSpec.makeMeasureSpec(ph, android.view.View.MeasureSpec.EXACTLY)); shape.layout(0, 0, pw, ph)
                for (b in listOf(R.id.w_prev, R.id.w_play, R.id.w_next)) shape.findViewById<android.view.View>(b).let { assertTrue("$name: a button is cut off", it.width >= 47 * d && it.height >= 47 * d) }
                val b = Bitmap.createBitmap(pw, ph, Bitmap.Config.ARGB_8888); shape.draw(android.graphics.Canvas(b))
                File(app.getExternalFilesDir(null), "widget-$name.png").outputStream().use { b.compress(Bitmap.CompressFormat.PNG, 100, it) }
            }
            Core.set("player.keys", ""); Core.setSetting("widget.letters", "0"); Core.setSetting("widget.corner", "1"); Core.pause()
        }
        // A widget style is saved under a name, comes back whole, and can be renamed and removed.
        rule.runOnUiThread { Core.setSetting("widget.clear", "40"); Core.setSetting("widget.style", "1") }; until("a look") { Core.opt("widget.clear") == "40" && Core.opt("widget.style") == "1" }
        tap("Menu"); scrollTo(hasText("Widgets")); tap("Widgets"); tap("Your styles"); tap("Save how it looks now")
        rule.onNode(hasSetTextAction()).performTextInput("Night drive"); tap("Save"); until("the style kept") { Core.get("widget.styles").let { "Night drive\t" in it && "widget.clear=40" in it && "widget.style=1" in it } }
        back("Your styles"); rule.runOnUiThread { Core.setSetting("widget.clear", "10"); Core.setSetting("widget.style", "0") }; until("another look") { Core.opt("widget.clear") == "10" && Core.opt("widget.style") == "0" }
        scrollTo(hasText("Widgets")); tap("Widgets"); tap("Your styles"); shot("29-widget-styles"); tap("Night drive"); until("the style back") { Core.opt("widget.clear") == "40" && Core.opt("widget.style") == "1" }
        back("Your styles"); rule.runOnUiThread { Core.setSetting("widget.clear", "10") }; until("a look of its own") { Core.opt("widget.clear") == "10" }
        scrollTo(hasText("Widgets")); tap("Widgets"); tap("Your styles"); tap("Rename a style"); tap("Night drive"); rule.onNode(hasSetTextAction()).performTextReplacement("Late"); tap("Save"); until("the new name") { Core.get("widget.styles").startsWith("Late\t") }
        tap("Remove a style"); tap("Late"); until("no styles") { Core.get("widget.styles").isEmpty() }
        back("Your widget styles"); back("Your styles"); rule.runOnUiThread { Core.setSetting("widget.clear", "10"); Core.setSetting("widget.style", "0") }
        // A settings page goes back to standard, all at once.
        rule.runOnUiThread { Core.setSetting("fade.seek", "0"); Core.setSetting("fade.cross", "7000") }; until("other fades") { Core.opt("fade.cross") == "7000" }
        tap("Menu"); scrollTo(hasText("Fades and gaps")); tap("Fades and gaps")
        scrollTo(hasText("Put this page back to standard")); tap("Put this page back to standard"); tap("Put it back")
        until("the standard fades") { Core.opt("fade.cross") == "5000" && Core.opt("fade.seek") == "1" }
        // The cover: a swipe changes the song, holding it opens the menu, a tap does what was picked.
        rule.runOnUiThread { Core.setSetting("look.line", "1"); Core.setSetting("look.tap", "4"); Core.playList(ListRef()) }; until("the picks") { Core.opt("look.tap") == "4" && Core.now.play == Play.Playing }
        val beside = hasContentDescription("Place in the song") and SemanticsMatcher.keyIsDefined(SemanticsActions.SetProgress)
        until("the thin line") { rule.onAllNodes(beside).fetchSemanticsNodes().isNotEmpty() }; shot("25-line")
        rule.onAllNodes(beside).onFirst().performSemanticsAction(SemanticsActions.SetProgress) { it(.5f) }; until("the middle") { Core.now.positionMs > Core.now.lengthMs * 2 / 5 }
        rule.onAllNodes(hasClickAction() and SemanticsMatcher("opens the player") { it.config.getOrNull(SemanticsActions.OnClick)?.label == "Open the player" }).onFirst().performClick()
        val cover = hasContentDescription("Cover") and hasClickAction()
        until("the cover") { rule.onAllNodes(cover).fetchSemanticsNodes().isNotEmpty() }
        val swiped = Core.now.song; rule.onNode(cover).performTouchInput { swipeLeft() }; until("the next song") { Core.now.song != swiped }
        rule.onNode(cover).performClick(); until("a tap pauses") { Core.now.play == Play.Paused }
        rule.onNode(cover).performSemanticsAction(SemanticsActions.OnLongClick); tap("Forward 10 seconds")
        rule.runOnUiThread { Core.setSetting("look.line", "0"); Core.setSetting("look.tap", "0") }; until("the picks gone") { Core.opt("look.tap") == "0" }
        // Presets are found by name, with their curves.
        tap("EQ"); rule.onAllNodesWithText("Save").onFirst().fetchSemanticsNode()
        rule.runOnUiThread { Native.ask(Do.LoadPreset, Pack().s(Native.ask(Do.Presets).let { it.i(); it.list { s() } }.first())) }
        val names = Native.ask(Do.Presets).let { it.i(); it.list { s() } }; until("the preset's name") { rule.onAllNodesWithText(names.first(), substring = true).fetchSemanticsNodes().isNotEmpty() }
        tap("Presets")
        sees(names[2]); rule.mainClock.advanceTimeBy(500); Thread.sleep(500); shot("24-presets")
        val wanted = names.drop(1).first { n -> names.count { it.contains(n, true) } == 1 } // a name that is not a part of another one
        rule.onNode(hasSetTextAction()).performTextReplacement(wanted); hideKeys()
        until("only that one") { rule.onAllNodes(hasText(names[1]) and hasClickAction() and hasSetTextAction().not()).fetchSemanticsNodes().isEmpty() || names[1] == wanted }
        rule.onAllNodes(hasText(wanted) and hasClickAction() and hasSetTextAction().not()).onFirst().performClick(); until("the preset") { Tone(Native.ask(Do.Knobs)).preset == wanted }
        // A band gets its own color, and gives it back.
        tap("EQ"); rule.runOnUiThread { Core.set("band.colors", "") }
        val bands = Native.ask(Do.Knobs).let { Tone(it).on(K.Parametric) }
        if (!bands) { rule.onAllNodesWithContentDescription("Equalizer menu").onFirst().performSemanticsAction(SemanticsActions.OnClick); tap("Use free bands") }
        if (Tone(Native.ask(Do.Knobs)).bands.isEmpty()) tap("Add band")
        tap("Menu for band 1", true); tap("Color"); sees("Brightness")
        for ((name, v) in listOf("Color" to 1 / 3f, "Strength" to 1f, "Brightness" to 1f)) rule.onNode(hasContentDescription(name) and SemanticsMatcher.keyIsDefined(SemanticsActions.SetProgress)).performSemanticsAction(SemanticsActions.SetProgress) { it(v) }
        rule.mainClock.advanceTimeBy(100); Thread.sleep(300); shot("20-band-color"); tap("Use it")
        until("the color to be kept") { Core.get("band.colors") == "0:00FF00" }; shot("21-band-colored")
        tap("Menu for band 1", true); tap("Color"); tap("Standard"); until("our color again") { Core.get("band.colors").isEmpty() }
        if (!bands) { rule.onAllNodesWithContentDescription("Equalizer menu").onFirst().performSemanticsAction(SemanticsActions.OnClick); tap("Use sliders") }
        rule.onAllNodesWithContentDescription("Equalizer menu").onFirst().performSemanticsAction(SemanticsActions.OnClick); tap("Lowest and highest slider")
        rule.onNode(hasContentDescription("Lowest slider in Hz")).performTextReplacement("50"); rule.onNode(hasContentDescription("Highest slider in Hz")).performTextReplacement("12000"); hideKeys(); tap("Set")
        until("the new ends") { Tone(Native.ask(Do.Knobs)).sliders.let { it.first().first == 50.0 && it.last().first == 12000.0 } }
    }

    @Test fun f_song_details_headphones_car_and_delete() {
        fun songs() = runBlocking { Core.io { Core.songs(Core.ids(ListRef()).toList()) } }
        val third = songs().first { it.name == "3.wav" }
        Thread.sleep(1100) // the file's date counts in seconds
        rule.runOnUiThread { rule.activity.writeTags(listOf(third), mapOf(0 to "Renamed é 🎧".toByteArray(), 6 to "1999".toByteArray())) {} }
        until("the new title") { songs().any { it.id == third.id && it.title == "Renamed é 🎧" && it.year == 1999 && it.artist == "Someone" } }
        tap("Library"); sees("Renamed é 🎧")
        // The whole list of headphones is in the app.
        assertTrue("headphones: ${Core.phones}", (Core.phones ?: 0) > 5000)
        val hd = Core.phones(Do.PhonesFind, "hd 600")
        assertTrue(hd.isNotEmpty() && hd[0].name.contains("600"))
        tap("EQ"); tap("Headphones"); sees("Headphone corrections")
        rule.onNode(hasSetTextAction()).performTextInput("hd 600")
        Native.ask(Do.Turn, Pack().i(K.Parametric.ordinal).d(1.0).i(0)) // free bands, as when it is tied to a headphone
        sees(hd[0].name); shot("8-headphones"); tap(hd[0].name); tap("Use it now")
        until("the correction") { Tone(Native.ask(Do.Knobs)).preset.startsWith(hd[0].name) }
        until("the pop-up to close") { rule.onAllNodes(hasText("Use it now")).fetchSemanticsNodes().isEmpty() }
        rule.runOnUiThread { rule.activity.onBackPressedDispatcher.onBackPressed() }
        // All its bands arrive whole, and the equalizer page opens with them.
        Native.ask(Do.Knobs).let { u ->
            val t = Tone(u)
            assertEquals("numbers left over", 0, u.left)
            assertTrue("bands: ${t.bands.size}", t.bands.size >= 5)
            for (b in t.bands) assertTrue("a band: ${b.toList()}", b[0].toInt() in 3..5 && b[1] == 0.0 && b[2] == 1.0 && b[3] in 20.0..20000.0 && abs(b[4]) <= 30 && b[5] in .05..20.0)
            assertTrue("a correction moves something", t.bands.any { it[4] != 0.0 })
        }
        tap("EQ"); until("every band's menu") { rule.onAllNodesWithContentDescription("Menu for band 1").fetchSemanticsNodes().isNotEmpty() }
        shot("28-headphone-bands")
        // What a car sees: lists, songs, and a song that starts when picked.
        lateinit var b: MediaBrowser
        val got = java.util.concurrent.ConcurrentHashMap<String, List<MediaBrowser.MediaItem>>()
        val seen = object : MediaBrowser.SubscriptionCallback() { override fun onChildrenLoaded(parent: String, kids: List<MediaBrowser.MediaItem>) { got[parent] = kids } }
        rule.runOnUiThread { b = MediaBrowser(app, android.content.ComponentName(app, PlayerService::class.java), object : MediaBrowser.ConnectionCallback() { override fun onConnected() { b.subscribe(b.root, seen) } }, null); b.connect() }
        until("the car's lists") { (got["root"]?.size ?: 0) >= 5 }
        val all = got["root"]!!.first { it.description.title == "All songs" }.mediaId!!
        rule.runOnUiThread { b.subscribe(all, seen) }
        until("the car's songs") { got[all]?.size == 3 }
        val pick = got[all]!!.first { it.description.title == "Second tone" }
        MediaController(app, b.sessionToken).transportControls.playFromMediaId(pick.mediaId, null)
        until("the car's pick") { Core.song?.title == "Second tone" && Core.now.play == Play.Playing }
        rule.runOnUiThread { b.disconnect(); Core.pause() }
        // The song check, on the screen: a steady tone at 9000 of 32767.
        val tone = songs().first { it.name == "2.wav" }
        val a = Measured(Native.ask(Do.Analyze, Pack().l(tone.id)))
        assertEquals(20 * log10(9000 / 32768.0), a.peak.first, .02)
        assertTrue(a.seconds > 19.9 && a.picture != null && a.verdict().isNotEmpty())
        tap("Library"); tap("Menu for Second tone", true); tap("Check the sound"); sees("Loudness through the song"); rule.mainClock.advanceTimeBy(500); Thread.sleep(500); shot("9-more")
        rule.runOnUiThread { rule.activity.onBackPressedDispatcher.onBackPressed() }
        val score = Native.ask(Do.Score); assertTrue(score.i() in 1..100)
        // One kind of output with its own settings, and the other driver, still playing.
        val kind = Core.device.kind
        fun own(id: String) = Core.settings(kind).first { it.id == "$id@$kind" }.value
        assertEquals("0", own("out.driver"))
        rule.runOnUiThread { Core.setSetting("out.driver@$kind", "2"); Core.play() }
        until("the other driver") { Core.now.driver.contains("OpenSL") && Core.now.play == Play.Playing }
        assertEquals("2", own("out.driver")); assertEquals("0", Core.settings().first { it.id == "out.driver" }.value)
        rule.runOnUiThread { Core.setSetting("out.driver@$kind", "") }
        until("the first driver again") { Core.now.driver.contains("AAudio") && Core.now.play == Play.Playing }
        assertEquals(0, Native.straight(48000)) // no USB device on this phone
        rule.runOnUiThread { Core.pause() }
        tap("Menu"); tap("Sound output"); sees("These are for"); rule.mainClock.advanceTimeBy(500); shot("10-output")
        // Delete, last.
        val gone = songs().first { it.name == "2.wav" }
        rule.runOnUiThread { rule.activity.deleteFiles(listOf(gone)) }
        until("the file to go") { !File(gone.uri).exists() && songs().size == 2 }
    }

    /** The owner's visuals, really drawn: in the window, full screen, on both pages, with their buttons and lists. */
    @Test fun g_visuals_on_both_pages_and_full_screen() {
        fun now() = Visuals.now!!
        fun draws(what: String) { val n = Visuals.now?.pictures ?: 0; until("pictures: $what", 90_000) { (Visuals.now?.pictures ?: 0) > n + 3 } }
        fun light(): Double { // how bright the middle of the phone is, 0 to 1
            val b = InstrumentationRegistry.getInstrumentation().uiAutomation.takeScreenshot()?.copy(Bitmap.Config.ARGB_8888, false) ?: return -1.0
            var sum = 0L; var n = 0
            for (y in b.height / 5 until b.height * 3 / 5 step 9) for (x in 0 until b.width step 9) { val c = b.getPixel(x, y); sum += (c shr 16 and 255) + (c shr 8 and 255) + (c and 255); n += 765 }
            return sum.toDouble() / n
        }
        rule.runOnUiThread { Core.setSetting("vis.seconds", "4"); Core.setSetting("vis.size", "0"); Core.repeat(RepeatMode.List); Core.playList(ListRef()) }
        until("sound") { Core.now.play == Play.Playing && Core.now.positionMs > 500 }
        val gaps = Core.now.gaps
        tap("Visuals")
        until("the first visual", 120_000) { Visuals.on && (Visuals.now?.pictures ?: 0) > 5 }
        assertTrue("a name", now().name.isNotEmpty()); assertEquals("left out", emptyList<Any>(), now().leftOut)
        assertTrue("how many: ${now().left}", now().left in 300..430)
        shot("30-visuals")
        // Nothing changes by itself now. Next, Like and Nope do what they say.
        val one = now().id
        draws("in the window"); assertEquals(one, now().id)
        tap("Next"); until("the next one", 120_000) { now().id != one }
        val two = now().id
        tap("Like"); until("liked") { now().liked && Core.get("visuals.votes").substringBefore('|').split(' ').contains(two) }
        tap("Nope"); until("another one after nope", 120_000) { now().id != two && !now().liked }
        assertEquals(listOf(two), Visuals.out(app).map { it.id })
        assertTrue(Core.get("visuals.votes").substringAfter('|').split(' ').contains(two))
        // Full screen by the button and back by the back button. The same one goes on.
        val three = now().id
        tap("Full screen", true); until("full screen") { Visuals.full && rule.onAllNodesWithContentDescription("Visuals, full screen").fetchSemanticsNodes().isNotEmpty() }
        draws("full screen"); shot("31-visuals-full")
        val bright = light(); println("full screen is $bright bright, ${now().look} at ${now().scale}, ${now().perSecond} a second")
        assertTrue("nothing to see: $bright", bright < 0 || bright > .004)
        val bars = java.util.concurrent.atomic.AtomicBoolean(true)
        rule.runOnUiThread { bars.set(androidx.core.view.ViewCompat.getRootWindowInsets(rule.activity.window.decorView)!!.isVisible(androidx.core.view.WindowInsetsCompat.Type.systemBars())) }
        assertFalse("the phone's bars still show", bars.get())
        until("the buttons to hide", 30_000) { rule.onAllNodesWithText("Nope").fetchSemanticsNodes().isEmpty() }
        tap("Visuals, full screen", true); sees("Nope"); assertTrue("the first tap only shows the buttons", Visuals.full)
        rule.runOnUiThread { rule.activity.onBackPressedDispatcher.onBackPressed() }
        until("the window again") { !Visuals.full && rule.onAllNodesWithText("Library").fetchSemanticsNodes().isNotEmpty() }
        assertEquals(three, now().id)
        // The equalizer page: the same show, no new start. A tap on the picture: full screen. The last button: back.
        tap("EQ"); until("the equalizer page") { rule.onAllNodesWithText("Preamp").fetchSemanticsNodes().isNotEmpty() }
        draws("on the equalizer page"); assertEquals(three, now().id); shot("32-visuals-eq")
        tap("Visuals", true); until("full screen from the equalizer") { Visuals.full }
        draws("full screen from the equalizer"); shot("33-visuals-eq-full")
        rule.runOnUiThread { Visuals.full(false) }
        until("the equalizer again") { rule.onAllNodesWithText("Preamp").fetchSemanticsNodes().isNotEmpty() }
        assertEquals(three, now().id)
        // Paused: the picture stands still. Playing: it goes on.
        rule.runOnUiThread { Core.pause() }; until("pause") { Core.now.play == Play.Paused }
        Thread.sleep(4000); Visuals.run { rule.runOnUiThread { look() } }; val still = now().pictures
        Thread.sleep(2000); rule.runOnUiThread { Visuals.look() }; assertEquals("still drawing while paused", still, now().pictures)
        // Paused, to another page and back: the picture is there again, and then it stands still again.
        tap("Library"); Thread.sleep(1500); rule.runOnUiThread { Visuals.look() }; val away = now().pictures
        tap("EQ"); until("a picture while paused", 60_000) { rule.runOnUiThread { Visuals.look() }; now().pictures >= away + 12 }
        shot("37-visuals-paused")
        Thread.sleep(5000); rule.runOnUiThread { Visuals.look() }; val rest = now().pictures
        Thread.sleep(2000); rule.runOnUiThread { Visuals.look() }; assertEquals("still drawing while paused, after coming back", rest, now().pictures)
        rule.runOnUiThread { Core.play() }; draws("after the pause")
        // The menu: the wall starts one, the kicked out one comes back.
        tap("Menu"); scrollTo(hasText("Visuals")); tap("Visuals"); sees("Open in"); sees("Groove: pulse, swirl, spin"); shot("34-visuals-menu")
        // The groove slider: twice as hard, at once, on the one that plays, and kept. Then back.
        assertEquals("100", Core.get("vis.groove").ifEmpty { "100" }); val hard = now().shake
        rule.runOnUiThread { Core.setSetting("vis.groove", "200") }
        until("twice the groove") { rule.runOnUiThread { Visuals.look() }; kotlin.math.abs(now().shake - 2 * hard) < 1e-3 }
        assertEquals("200", Core.settings().first { it.id == "vis.groove" }.value)
        rule.runOnUiThread { Core.setSetting("vis.groove", "100") }
        until("the groove as it was") { rule.runOnUiThread { Visuals.look() }; kotlin.math.abs(now().shake - hard) < 1e-3 }
        tap("Kicked out"); tap("Bring back"); until("nobody out") { Visuals.out(app).isEmpty() }
        rule.runOnUiThread { rule.activity.onBackPressedDispatcher.onBackPressed() }
        tap("The wall"); sees("Note Storm"); shot("35-visuals-wall")
        scrollTo(hasText("Knotwork")); tap("Knotwork"); until("the one from the wall", 120_000) { now().look == "knotwork" }
        assertTrue(rule.onAllNodesWithText("Shuffle").fetchSemanticsNodes().isNotEmpty())
        // The 3D shine: half on this one. The real 3D ones have none, and one of them is heavy: watch the sound.
        assertTrue(now().canShine); val shiny = now().shine
        rule.runOnUiThread { Core.setSetting("vis.shine", "50") }
        until("half the shine") { rule.runOnUiThread { Visuals.look() }; kotlin.math.abs(now().shine - shiny / 2) < 1e-3 }
        shot("38-visuals-shine-half"); rule.runOnUiThread { Core.setSetting("vis.shine", "100") }
        for (id in listOf("rig-3d", "woods-3d", "drive-3d", "rain-3d", "guitar-3d", "wax-3d", "temple-3d", "garden-3d", "shroom-3d", "planet-3d")) {
            val g = Core.now.gaps
            rule.runOnUiThread { Visuals.start(app, id) }; until("$id", 120_000) { now().look == id }
            draws(id); Thread.sleep(3000); shot("39-visuals-$id")
            println("visuals: $id at ${now().scale}, ${now().perSecond} a second, gaps in the sound ${Core.now.gaps - g}"); assertFalse(now().canShine)
        }
        // It changes by itself.
        rule.runOnUiThread { Core.setSetting("vis.seconds", "0") }; until("one by itself", 120_000) { now().look != "planet-3d" }
        // A photo of his own, sideways as a phone stores it.
        val b = Bitmap.createBitmap(1600, 900, Bitmap.Config.ARGB_8888).apply { eraseColor(android.graphics.Color.MAGENTA) }
        val file = java.io.ByteArrayOutputStream().also { b.compress(Bitmap.CompressFormat.JPEG, 90, it) }.toByteArray()
        assertTrue(Visuals.usePhoto(app, file)); assertTrue(Visuals.hasPhoto(app)); assertFalse(Visuals.usePhoto(app, "nonsense".toByteArray()))
        rule.runOnUiThread { Core.setSetting("vis.seconds", "4"); Visuals.start(app, "photo-star") }; until("the photo look", 120_000) { now().look == "photo-star" }
        draws("the photo"); shot("36-visuals-photo")
        rule.runOnUiThread { Visuals.dropPhoto(app) }
        println("visuals: ${now().pictures} pictures, gaps in the sound before $gaps, after ${Core.now.gaps}, left out ${now().leftOut}")
        assertEquals("left out", emptyList<Any>(), now().leftOut)
        tap("Visuals"); until("off") { !Visuals.on }
        rule.runOnUiThread { Core.pause() }
    }

    @Test fun h_only_music_and_a_file_from_another_app() {
        val dir = File(app.filesDir, "music only")
        val rings = File(dir, "Ringtones").also { it.mkdirs() }; val memos = File(dir, "Voice Recorder").also { it.mkdirs() }
        wav(File(dir, "a.wav"), 119, 440.0, "Has 119", "Tester"); wav(File(dir, "b.wav"), 120, 440.0, "Has 120", "Tester")
        wav(File(rings, "c.wav"), 121, 440.0, "A ringtone", "Tester"); wav(File(memos, "d.wav"), 121, 440.0, "A memo", "Tester")
        fun names() = runBlocking { Core.io { Core.songs(Core.ids(ListRef()).toList()).map { it.title }.sorted() } }
        fun set(id: String, v: String) { rule.runOnUiThread { Core.setSetting(id, v) }; until("$id at $v") { Core.opt(id) == v } }
        set("lib.shortest", "0"); set("lib.music", "0")
        rule.runOnUiThread { Core.pause(); Core.setRoots(listOf(dir.path)) }
        until("all four", 60_000) { names().size == 4 && Core.scanning == null }
        val short = runBlocking { Core.io { Core.songs(Core.ids(ListRef()).toList()).first { it.title == "Has 119" } } }
        rule.runOnUiThread { Core.like(short.id, 1) }
        set("lib.shortest", "120"); set("lib.music", "1")
        rule.runOnUiThread { Core.scan(false) }
        until("the short one and the two sounds out", 60_000) { names() == listOf("Has 120") && Core.scanning == null }
        until("said so") { Core.message?.contains("Left out: 1 shorter than 2:00, 2 not music") == true }
        // On the settings page: minutes and seconds, how many, and a scan right there once it is changed.
        tap("Menu"); tap("Find"); rule.onNode(hasSetTextAction()).performTextReplacement("shorter than"); hideKeys()
        sees("2:00"); sees("Left out for this: 1"); shot("40-shortest")
        tap("2:00"); until("the field") { rule.onAllNodes(hasSetTextAction()).fetchSemanticsNodes().isNotEmpty() }
        rule.onAllNodes(hasSetTextAction()).onLast().performTextReplacement("1:59"); tap("Set")
        sees("1:59"); sees("Changed. Your lists follow"); hideKeys(); scrollTo(hasText("Scan now")); shot("41-scan-now")
        tap("Scan now")
        until("it is back", 60_000) { names() == listOf("Has 119", "Has 120") && Core.scanning == null }
        until("said that too") { Core.message?.contains("Left out: 2 not music") == true }
        assertEquals("its like came back", 1, runBlocking { Core.io { Core.songs(listOf(short.id)) } }.first().liked)
        assertTrue(File(rings, "c.wav").exists() && File(memos, "d.wav").exists() && File(dir, "a.wav").exists())

        // The phone's own word for a ringtone, and a short file handed over by another app.
        if (Build.VERSION.SDK_INT >= 29) {
            fun give(name: String, folder: String, seconds: Int, ring: Boolean): android.net.Uri {
                val v = android.content.ContentValues().apply { put("_display_name", name); put("mime_type", "audio/x-wav"); put("relative_path", folder); if (ring) put("is_ringtone", 1) }
                val u = app.contentResolver.insert(android.provider.MediaStore.Audio.Media.EXTERNAL_CONTENT_URI, v)!!
                val f = File(app.cacheDir, "give.wav"); wav(f, seconds, 500.0, name.substringBefore('.'), "Tester")
                app.contentResolver.openOutputStream(u)!!.use { o -> f.inputStream().use { it.copyTo(o) } }
                return u
            }
            val ring = give("Unleashed ring.wav", "Ringtones", 5, true); val clip = give("Handed over.wav", "Music", 40, false)
            try {
                val told = Unpack(Native.notMusic()).list { s() }
                assertTrue("the phone's list: $told", told.any { it.endsWith("Ringtones/Unleashed ring.wav") } && told.none { it.endsWith("Handed over.wav") })
                rule.runOnUiThread { InstrumentationRegistry.getInstrumentation().callActivityOnNewIntent(rule.activity, android.content.Intent(android.content.Intent.ACTION_VIEW).setDataAndType(clip, "audio/x-wav")) }
                until("the file from outside") { Core.song?.title == "Handed over" && Core.now.play == Play.Playing && Core.now.positionMs > 500 }
                assertEquals("alone", 1, Core.now.count)
                assertEquals("not in the lists", listOf("Has 119", "Has 120"), names())
                shot("42-handed-over")
                rule.runOnUiThread { Core.pause() }
            } finally { app.contentResolver.delete(ring, null, null); app.contentResolver.delete(clip, null, null) }
        }
        val offered = app.packageManager.queryIntentActivities(android.content.Intent(android.content.Intent.ACTION_VIEW).setDataAndType(android.net.Uri.parse("content://some.app/1"), "audio/mpeg"), 0)
        assertTrue("offered to other apps", offered.any { it.activityInfo.packageName == app.packageName })
    }
}
