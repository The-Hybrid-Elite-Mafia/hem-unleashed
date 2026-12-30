// HEM Unleashed. Copyright (C) 2026 Hybrid Elite Mafia. GPL-3.0-or-later.
package com.hybridelitemafia.unleashed.player

import android.os.*
import android.view.*
import android.view.accessibility.AccessibilityNodeInfo
import androidx.test.core.app.ActivityScenario
import androidx.test.ext.junit.runners.AndroidJUnit4
import androidx.test.platform.app.InstrumentationRegistry
import kotlinx.coroutines.runBlocking
import org.junit.Assert.*
import org.junit.Test
import org.junit.runner.RunWith
import java.io.File
import java.nio.ByteBuffer
import java.nio.ByteOrder

/** Frame times and memory of the real app, with the screen's own clock running. Prints them; it only fails when the app does not work. */
@RunWith(AndroidJUnit4::class)
class MeasureTest {
    private val ins = InstrumentationRegistry.getInstrumentation()
    private val app = ins.targetContext
    private fun until(what: String, f: () -> Boolean) { val end = SystemClock.uptimeMillis() + 60_000; while (!f()) { if (SystemClock.uptimeMillis() > end) {
            ins.uiAutomation.takeScreenshot()?.let { b -> File(app.getExternalFilesDir(null), "failed-measure.png").outputStream().use { b.compress(android.graphics.Bitmap.CompressFormat.PNG, 100, it) } }
            val seen = ArrayList<String>()
            fun look(n: AccessibilityNodeInfo?) { if (n == null) return; (n.text ?: n.contentDescription)?.let { seen += "$it" }; for (i in 0 until n.childCount) look(n.getChild(i)) }
            look(ins.uiAutomation.rootInActiveWindow)
            throw AssertionError("Waited too long: $what. Message=${Core.message} on the screen: ${seen.joinToString(" | ").take(700)}")
        }
        // The reader keeps old copies of the screen, and once never noticed the new one. Setting its options again empties that memory.
        if (System.currentTimeMillis() / 50 % 20 == 0L) ins.uiAutomation.serviceInfo = ins.uiAutomation.serviceInfo
        Thread.sleep(50) } }
    private fun find(n: AccessibilityNodeInfo?, words: String): AccessibilityNodeInfo? {
        if (n == null) return null
        if (n.text?.toString() == words || n.contentDescription?.toString() == words) return n
        for (i in 0 until n.childCount) find(n.getChild(i), words)?.let { return it }
        return null
    }
    private fun tap(words: String) = until("a button: $words") {
        var n = find(ins.uiAutomation.rootInActiveWindow, words)
        while (n != null && !n.isClickable) n = n.parent
        n?.performAction(AccessibilityNodeInfo.ACTION_CLICK) == true
    }
    private fun swipe(w: Int, h: Int, up: Boolean) {
        val from = SystemClock.uptimeMillis()
        val a = h * if (up) .68f else .45f; val b = h * if (up) .45f else .68f
        for (i in 0..12) {
            val e = MotionEvent.obtain(from, SystemClock.uptimeMillis(), when (i) { 0 -> MotionEvent.ACTION_DOWN; 12 -> MotionEvent.ACTION_UP; else -> MotionEvent.ACTION_MOVE }, w / 2f, a + (b - a) * i / 12, 0)
            e.source = InputDevice.SOURCE_TOUCHSCREEN
            ins.uiAutomation.injectInputEvent(e, true); e.recycle(); Thread.sleep(8)
        }
    }

    @Test fun frames_and_memory() {
        val dir = File(app.filesDir, "many").apply { mkdirs() }
        val n = 44100 * 2
        val b = ByteBuffer.allocate(44 + n * 2).order(ByteOrder.LITTLE_ENDIAN)
        b.put("RIFF".toByteArray()).putInt(b.capacity() - 8).put("WAVEfmt ".toByteArray()).putInt(16).putShort(1).putShort(1).putInt(44100).putInt(88200).putShort(2).putShort(16).put("data".toByteArray()).putInt(n * 2)
        for (i in 0 until n) b.putShort((Math.sin(i * .06) * 9000).toInt().toShort())
        repeat(200) { File(dir, "Song %03d.wav".format(it)).writeBytes(b.array()) }
        ActivityScenario.launch(MainActivity::class.java).use { s ->
            until("the app") { Core.ready }
            tap("No more tips") // a fresh app explains itself first
            until("no tips") { Core.opt("look.tips") == "0" }
            Native.ask(Do.SetOption, Pack().s("lib.shortest").s("0"))
            s.onActivity { Core.setRoots(listOf(dir.path)) }
            until("the songs") { runBlocking { Core.io { Core.ids(ListRef()).size } } == 200 && Core.scanning == null }
            val parts = java.util.concurrent.ConcurrentLinkedQueue<LongArray>()
            val kinds = listOf("screen" to FrameMetrics.LAYOUT_MEASURE_DURATION, "record" to FrameMetrics.DRAW_DURATION, "draw" to FrameMetrics.COMMAND_ISSUE_DURATION, "hand over" to FrameMetrics.SWAP_BUFFERS_DURATION)
            val times = java.util.Collections.synchronizedList(ArrayList<Long>())
            val listen = Window.OnFrameMetricsAvailableListener { _, m, _ -> times += m.getMetric(FrameMetrics.TOTAL_DURATION); parts += LongArray(kinds.size) { m.getMetric(kinds[it].second) } }
            var w = 0; var h = 0
            s.onActivity { it.window.addOnFrameMetricsAvailableListener(listen, Handler(Looper.getMainLooper())); w = it.window.decorView.width; h = it.window.decorView.height; Core.playList(ListRef()) }
            until("sound") { Core.now.play == Play.Playing }
            fun report(name: String, act: () -> Unit) {
                Thread.sleep(1500); times.clear(); parts.clear(); act()
                val t = times.toList().sorted()
                Runtime.getRuntime().gc(); Thread.sleep(300)
                val m = Debug.MemoryInfo().also { Debug.getMemoryInfo(it) }
                fun mb(k: String) = "%.0f".format((m.getMemoryStat(k)?.toDoubleOrNull() ?: 0.0) / 1024)
                fun at(q: Double) = if (t.isEmpty()) 0.0 else t[((t.size - 1) * q).toInt()] / 1e6
                val split = parts.toList(); val each = kinds.indices.joinToString { i -> kinds[i].first + " %.1f".format((split.map { it[i] }.sorted().getOrElse(split.size / 2) { 0 }) / 1e6) }
                println("MEASURE $name ${w}x$h: ${t.size} frames, middle %.1f ms, slow 5%% %.1f ms, slowest %.1f ms; middle of each step: $each; memory MB total ${mb("summary.total-pss")}, pictures ${mb("summary.graphics")}, native ${mb("summary.native-heap")}, java ${mb("summary.java-heap")}".format(at(.5), at(.95), at(1.0)))
            }
            report("player playing") { Thread.sleep(5000) }
            tap("Library"); until("the list") { find(ins.uiAutomation.rootInActiveWindow, "Song 001") != null }
            report("library scrolling") { repeat(6) { swipe(w, h, true) }; repeat(6) { swipe(w, h, false) } }
            tap("EQ")
            report("equalizer playing") { Thread.sleep(5000) }
            s.onActivity { Core.pause() }
        }
    }
}
