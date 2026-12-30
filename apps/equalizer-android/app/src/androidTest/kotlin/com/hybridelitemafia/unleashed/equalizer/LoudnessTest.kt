// HEM Unleashed. Copyright (C) 2026 Hybrid Elite Mafia. GPL-3.0-or-later.
package com.hybridelitemafia.unleashed.equalizer

import android.Manifest
import android.media.*
import android.media.audiofx.Visualizer
import android.util.Log
import androidx.test.ext.junit.runners.AndroidJUnit4
import androidx.test.platform.app.InstrumentationRegistry
import androidx.test.rule.GrantPermissionRule
import org.junit.*
import org.junit.runner.RunWith
import java.util.Random
import kotlin.math.*

/** How loud a loud, music-like sound stays through the built-in presets. The middle (300 Hz to 5 kHz) is what the ear calls loudness. */
@RunWith(AndroidJUnit4::class)
class LoudnessTest {
    @get:Rule val may: GrantPermissionRule = GrantPermissionRule.grant(Manifest.permission.RECORD_AUDIO)
    private val rate = 48000

    /** Pink noise with a kick, squeezed like a finished master: average about 9 dB under full. */
    private fun master(): ShortArray {
        val r = Random(3); val low = DoubleArray(7); val k = doubleArrayOf(.99886, .99332, .969, .8665, .55, -.7616, 0.0); val g = doubleArrayOf(.0555179, .0750759, .153852, .3104856, .5329522, -.016898, .5362)
        val x = DoubleArray(rate * 2) { i -> val w = r.nextGaussian(); for (b in 0..6) low[b] = k[b] * low[b] + g[b] * w; val t = i % (rate / 2) / rate.toDouble(); low.sum() * .10 + .7 * exp(-t * 10) * sin(2 * PI * 55 * t) }
        val y = DoubleArray(x.size) { tanh(x[it] * 1.3) * .93 }
        Log.i("HEM", "loud: source average ${"%.1f".format(10 * log10(y.sumOf { it * it } / y.size))} dB")
        return ShortArray(y.size) { (y[it] * 32767).toInt().toShort() }
    }
    private class Goertzel(val k: Double)
    private val at = generateSequence(400.0) { it * 1.35 }.takeWhile { it < 5000 }.map { Goertzel(2 * cos(2 * PI * round(it * 1024 / rate) / 1024)) }.toList().toTypedArray()
    private val fade = DoubleArray(1024) { .5 - .5 * cos(2 * PI * it / 1024) }
    private fun middle(m: Visualizer): Pair<Double, Double> {
        Thread.sleep(900)
        var mid = 0.0; var rms = 0.0; val times = 40; val raw = ByteArray(1024); val p = Visualizer.MeasurementPeakRms()
        repeat(times) {
            Thread.sleep(50); m.getWaveForm(raw); m.getMeasurementPeakRms(p); rms += 10.0.pow(p.mRms / 1000.0)
            for (g in at) { val k = g.k; var a = 0.0; var b = 0.0; for (n in 0 until 1024) { val c = ((raw[n].toInt() and 255) - 128) * fade[n] + k * a - b; b = a; a = c }; mid += a * a + b * b - k * a * b }
        }
        return 10 * log10(mid / times) to 10 * log10(rms / times)
    }
    @Test fun loudMusic() {
        val x = master()
        val c = InstrumentationRegistry.getInstrumentation().targetContext
        c.stopService(android.content.Intent(c, EqService::class.java))
        c.getSystemService(AudioManager::class.java).run { setStreamVolume(AudioManager.STREAM_MUSIC, getStreamMaxVolume(AudioManager.STREAM_MUSIC), 0) }
        val t = AudioTrack.Builder().setTransferMode(AudioTrack.MODE_STATIC).setBufferSizeInBytes(x.size * 2)
            .setAudioFormat(AudioFormat.Builder().setSampleRate(rate).setEncoding(AudioFormat.ENCODING_PCM_16BIT).setChannelMask(AudioFormat.CHANNEL_OUT_MONO).build())
            .setAudioAttributes(AudioAttributes.Builder().setUsage(AudioAttributes.USAGE_MEDIA).build()).build()
        t.write(x, 0, x.size); t.setLoopPoints(0, x.size, -1); t.play()
        val got = HashMap<String, Double>()
        val eq = DirectEq(t.audioSessionId, Detail.Normal)
        val m = Visualizer(0).also { it.captureSize = 1024; it.scalingMode = Visualizer.SCALING_MODE_AS_PLAYED; it.measurementMode = Visualizer.MEASUREMENT_MODE_PEAK_RMS; it.enabled = true }
        try {
            eq.power(false); val off = middle(m); Log.i("HEM", "loud: EQ off, all ${"%.1f".format(off.second)}")
            fun say(name: String, s: Shape) { eq.load(s); eq.power(true); val v = middle(m); got[name] = v.first - off.first; Log.i("HEM", "loud: %-34s middle %+.1f  all %+.1f".format(name, v.first - off.first, v.second - off.second)) }
            val flat = Sound()
            for (l in listOf(true, false)) say("Flat, limiter $l", Shape(flat, Squeeze(), l, 0.0, Room(1.0)))
            say("Flat, compressor on", Shape(flat, Squeeze(on = true), true, 0.0, Room(0.0)))
            for (p in Native.builtIns.filter { it.name == "Bass Heavy" }) for (keep in listOf(1.0, .5, 0.0)) for (l in listOf(true, false))
                say("${p.name} ${if (keep == 1.0) "Full" else if (keep == .5) "Half" else "None"} limiter $l (${p.sound.preamp})", Shape(p.sound, Squeeze(), l, 0.0, Room(keep)))
            Assert.assertTrue("flat changes nothing: $got", abs(got.getValue("Flat, limiter true")) < 1.5)
            Assert.assertTrue("boosts without a big drop: $got", got.getValue("Bass Heavy None limiter true (-10.0)") > -4.5)
        } finally { m.release(); eq.release(); t.release() }
    }
}
