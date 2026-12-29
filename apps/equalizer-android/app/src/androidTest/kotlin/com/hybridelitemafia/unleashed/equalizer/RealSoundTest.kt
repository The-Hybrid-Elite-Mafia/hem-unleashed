// HEM Unleashed. Copyright (C) 2026 Hybrid Elite Mafia. GPL-3.0-or-later.
package com.hybridelitemafia.unleashed.equalizer

import android.content.Context
import android.media.*
import android.media.audiofx.Visualizer
import android.util.Log
import androidx.test.ext.junit.runners.AndroidJUnit4
import androidx.test.platform.app.InstrumentationRegistry
import androidx.test.rule.GrantPermissionRule
import org.junit.*
import org.junit.Assert.*
import org.junit.runner.RunWith
import kotlin.math.*

/** Plays test tones through the phone's real filter and measures what comes out with the phone's own meter. */
@RunWith(AndroidJUnit4::class)
class RealSoundTest {
    @get:Rule val may: GrantPermissionRule = GrantPermissionRule.grant(android.Manifest.permission.RECORD_AUDIO)
    private val audio = InstrumentationRegistry.getInstrumentation().targetContext.getSystemService(Context.AUDIO_SERVICE) as AudioManager
    private val rate = 48000
    private lateinit var meter: Visualizer
    private lateinit var track: AudioTrack
    private var eq: DirectEq? = null
    private val full = Room(1.0)

    @Before fun open() {
        InstrumentationRegistry.getInstrumentation().targetContext.stopService(android.content.Intent(InstrumentationRegistry.getInstrumentation().targetContext, EqService::class.java))
        audio.setStreamVolume(AudioManager.STREAM_MUSIC, audio.getStreamMaxVolume(AudioManager.STREAM_MUSIC), 0)
        meter = Visualizer(0).apply { enabled = false; measurementMode = Visualizer.MEASUREMENT_MODE_PEAK_RMS; enabled = true }
        track = AudioTrack.Builder().setTransferMode(AudioTrack.MODE_STATIC).setBufferSizeInBytes(rate * 4)
            .setAudioFormat(AudioFormat.Builder().setSampleRate(rate).setEncoding(AudioFormat.ENCODING_PCM_16BIT).setChannelMask(AudioFormat.CHANNEL_OUT_STEREO).build())
            .setAudioAttributes(AudioAttributes.Builder().setUsage(AudioAttributes.USAGE_MEDIA).build()).build()
    }
    @After fun close() { eq?.release(); track.release(); meter.release() }

    /** Whole cycles in the loop, so it never clicks. */
    private fun play(hz: Double, db: Double = -20.0, left: Boolean = true, right: Boolean = true) {
        val a = 32767 * 10.0.pow(db / 20)
        val x = ShortArray(rate * 2) { i -> if (if (i % 2 == 0) left else right) (a * sin(2 * PI * hz.roundToInt() * (i / 2) / rate)).roundToInt().toShort() else 0 }
        hush()
        track.write(x, 0, x.size)
        track.setLoopPoints(0, rate, -1)
        track.play()
    }
    private fun hush() { if (track.state == AudioTrack.STATE_INITIALIZED) track.stop() }
    private class Read(val rms: Double, val peak: Double)
    private fun read(): Read {
        Thread.sleep(1500)  // past the change and one whole meter window
        val m = Visualizer.MeasurementPeakRms()
        assertEquals(Visualizer.SUCCESS, meter.getMeasurementPeakRms(m))
        return Read(m.mRms / 100.0, m.mPeak / 100.0)
    }
    private fun shape(s: Sound = Sound(), c: Squeeze = Squeeze(), limiter: Boolean = false, balance: Double = 0.0, room: Room = full) = Shape(s, c, limiter, balance, room)
    private fun on(d: Detail = Detail.Normal) = DirectEq(track.audioSessionId, d).also { eq = it }

    private val sound = Sound(sliders = listOf(6.0, 5.0, 3.0, 0.0, -2.0, -3.0, -1.0, 2.0, 4.0, 5.0).mapIndexed { i, g -> 31.25 * 2.0.pow(i) to g })
    private fun curve(d: Detail, allowed: Double) {
        val e = on(d)
        val at = listOf(31.0, 62.0, 125.0, 500.0, 1000.0, 4000.0, 12000.0)
        var worst = 0.0
        val told = StringBuilder()
        for (f in at) {
            play(f)
            assertTrue(e.load(shape())); e.power(true)
            val flat = read().rms
            assertTrue("the phone must take the curve", e.load(shape(sound)))
            val got = read().rms - flat
            val want = Native.curve(sound.pack(), doubleArrayOf(f)).let { it[0] + it[1] }
            told.append(" ${f.toInt()}:%.2f/%.2f".format(got, want))
            worst = max(worst, abs(got - want))
        }
        Log.i("HEMSOUND", "$d ${e.points} points, got/drawn$told, worst %.2f".format(worst))
        assertTrue("$d: off by $worst dB:$told", worst < allowed)
    }
    @Test fun curveQuick() = curve(Detail.Quick, 1.5)
    @Test fun curveNormal() = curve(Detail.Normal, 1.0)
    @Test fun curveFine() = curve(Detail.Fine, .7)
    @Test fun curveSimple() = curve(Detail.Simple, 3.5)

    @Test fun eachSideOnItsOwn() {
        val e = on()
        val s = Sound(parametric = true, bands = listOf(Band(side = 1, hz = 1000.0, db = 9.0, q = 1.0)))
        play(1000.0, right = false); e.load(shape()); e.power(true); val flat = read().rms
        e.load(shape(s)); assertEquals("left band on the left", 9.0, read().rms - flat, .7)
        play(1000.0, left = false); assertEquals("left band leaves the right alone", 0.0, read().rms - flat, .7)
        e.load(shape(balance = -1.0)); assertTrue("all the way left silences the right", read().rms < flat - 50)
        e.load(shape(balance = .5)); assertEquals("half right leaves the right alone", 0.0, read().rms - flat, .7)
        play(1000.0, right = false); assertEquals("and halves the left", -6.0, read().rms - flat, .7)
    }
    @Test fun preampAndRoom() {
        val e = on()
        play(1000.0); e.load(shape()); e.power(true); val flat = read().rms
        val s = Sound(preamp = -10.0)
        for ((room, want) in listOf(Room(1.0) to -10.0, Room(.5) to -5.0, Room(0.0) to 0.0, Room(1.0, 7.0) to -3.0)) { e.load(shape(s, room = room)); assertEquals("$room", want, read().rms - flat, .4) }
        e.power(false); assertEquals("off is untouched", 0.0, read().rms - flat, .4)
    }
    @Test fun limiter() {
        val e = on()
        play(1000.0, -3.0)
        e.load(shape(Sound(preamp = 12.0), limiter = true)); e.power(true)
        val r = read()
        Log.i("HEMSOUND", "limiter: peak ${r.peak}")
        assertTrue("held under full: ${r.peak}", r.peak < -.2)
    }
    @Test fun compressor() {
        val e = on()
        play(1000.0, -6.0); e.load(shape()); e.power(true); val flat = read().rms
        val c = Squeeze(on = true, threshold = -30.0, ratio = 4.0, knee = 0.0)
        e.load(shape(c = c)); val down = read().rms - flat
        e.load(shape(c = c.copy(ratio = 2.0))); val less = read().rms - flat
        e.load(shape(c = c.copy(gain = 10.0))); val up = read().rms - flat
        e.load(shape(c = c.copy(hz = 300.0))); val above = read().rms - flat
        e.load(shape(c = c.copy(ratio = 1.0, threshold = 0.0, gate = -3.0, expand = 4.0))); val gated = read().rms - flat
        Log.i("HEMSOUND", "compressor: 4:1 $down, 2:1 $less, gain +10 $up, above its Frequency $above, noise gate $gated")
        assertTrue("4:1 turns it down: $down", down < -12)
        assertTrue("2:1 turns it down less: $less", less > down + 3 && less < -6)
        assertEquals("gain knob", 10.0, up - down, 1.0)
        assertEquals("sound above Frequency passes", 0.0, above, .7)
        assertTrue("noise gate turns down what is under it: $gated", gated < -3)
    }
    /** When the phone's volume is down there is free room for boosts, and the limiter must leave it alone. */
    @Test fun lowVolumeIsFreeRoom() {
        val e = on()
        play(1000.0, -3.0)
        e.load(shape(limiter = true)); e.power(true)
        val most = audio.getStreamMaxVolume(AudioManager.STREAM_MUSIC)
        val low = (most downTo 0).first { audio.getStreamVolumeDb(AudioManager.STREAM_MUSIC, it, AudioDeviceInfo.TYPE_BUILTIN_SPEAKER) < -14 }
        audio.setStreamVolume(AudioManager.STREAM_MUSIC, low, 0)
        val flat = read().rms
        e.load(shape(Sound(preamp = 10.0), limiter = true, room = Room(1.0, 14.0)))
        val up = read().rms - flat
        Log.i("HEMSOUND", "volume $low of $most, meter $flat, +10 dB gives $up")
        assertEquals("a 10 dB boost comes through whole at low volume", 10.0, up, .7)
    }

    /** The whole app at work on another app: needs the stand-in music app from apps/suno-test/tone on the phone. */
    @Test fun onlyThePickedApp() {
        val i = InstrumentationRegistry.getInstrumentation()
        val tone = "com.hybridelitemafia.unleashed.tone"
        Assume.assumeTrue("the stand-in music app is on this phone", try { i.targetContext.packageManager.getPackageInfo(tone, 0); true } catch (_: android.content.pm.PackageManager.NameNotFoundException) { false })
        fun shell(c: String) = android.os.ParcelFileDescriptor.AutoCloseInputStream(i.uiAutomation.executeShellCommand(c)).use { String(it.readBytes()) }
        fun until(what: String, f: () -> Boolean) { val end = System.currentTimeMillis() + 30_000; while (!f()) { assertTrue("$what: ${Store.now}", System.currentTimeMillis() < end); Thread.sleep(200) } }
        fun change(f: (Saved) -> Saved) = i.runOnMainSync { Store.change(f) }
        i.runOnMainSync { Store.start(i.targetContext) }
        val quieter = Sound(sliders = Sound().sliders.map { (hz, _) -> hz to -8.0 })
        change { Saved(everything = false, limiter = false, suggest = false, sound = quieter) }
        shell("am start -W -n com.hybridelitemafia.unleashed.equalizer/.MainActivity")
        try {
            shell("am start -W -n $tone/.ToneActivity --ez announce true")
            until("the app shows up by itself") { tone in Store.saved.apps }
            assertFalse("a new app starts off", Store.saved.apps[tone]!!.on && Store.now.attached)
            val flat = read().rms
            change { it.copy(apps = it.apps.mapValues { a -> a.value.copy(on = true) }) }
            until("we sit on it") { Store.now.attached && Store.now.taken }
            assertEquals("picked app is changed", -8.0, read().rms - flat, .7)
            change { it.copy(presets = listOf(Preset("Its own", Sound(sliders = Sound().sliders.map { (hz, _) -> hz to -3.0 }), true)), apps = it.apps.mapValues { a -> a.value.copy(preset = "Its own") }) }
            until("its own preset") { abs(read().rms - flat + 3) < .4 }  // a slow phone needs a moment to take every point
            assertEquals("and it stays", -3.0, read().rms - flat, .4)
            change { it.copy(on = false) }
            until("we let go") { !Store.now.attached }
            assertEquals("off leaves it alone", 0.0, read().rms - flat, .4)
            Log.i("HEMSOUND", "one app: picked, own preset and off all measured")
        } finally { shell("am start -W -n $tone/.ToneActivity --ez stop true"); change { Saved() } }
    }
    /** Played for tests/check_wav.py, which listens to what the virtual phone's speaker really gets. Works on everything (0), then on one app. */
    @Test fun forTheRecording() {
        val most = audio.getStreamMaxVolume(AudioManager.STREAM_MUSIC)
        val low = (most downTo 0).first { audio.getStreamVolumeDb(AudioManager.STREAM_MUSIC, it, AudioDeviceInfo.TYPE_BUILTIN_SPEAKER) < -14 }
        for (all in listOf(true, false)) {
            hush(); Thread.sleep(500); eq?.release()
            val e = DirectEq(if (all) 0 else track.audioSessionId, Detail.Normal).also { eq = it }
            fun part(volume: Int, on: Boolean, x: Shape) {
                hush(); audio.setStreamVolume(AudioManager.STREAM_MUSIC, volume, 0); assertTrue(e.load(x)); e.power(on); Thread.sleep(1500)
                play(1000.0, -12.0); Thread.sleep(3500)
            }
            val peak = Sound(parametric = true, bands = listOf(Band(hz = 1000.0, db = 6.0, q = 1.0)))
            part(most, false, shape())                                             // 0: as it is
            part(most, true, shape(peak))                                          // 1: +6 dB
            part(most, true, shape(Sound(preamp = 24.0), limiter = true))          // 2: +24 dB into the limiter
            part(low, false, shape())                                              // 3: low volume, as it is
            part(low, true, shape(Sound(preamp = 20.0), limiter = true, room = Room(1.0, 14.0)))  // 4: +20 dB at low volume, room for all but a little
        }
        hush()
    }
}
