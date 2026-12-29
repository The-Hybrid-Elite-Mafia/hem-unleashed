// HEM Unleashed. Copyright (C) 2026 Hybrid Elite Mafia. GPL-3.0-or-later.
package com.hybridelitemafia.unleashed.equalizer

import android.media.audiofx.Visualizer
import androidx.compose.runtime.*
import kotlin.math.*

/** What the phone is really playing, by pitch, from the phone's own analyzer. It shows the shape, not how loud it is. No reading, no bars. */
class Bars {
    var allowed by mutableStateOf(false)
    var showing by mutableStateOf(false)
    /** 0 to 1 for each bar, or empty. */
    var levels by mutableStateOf(FloatArray(0), neverEqualPolicy()); private set
    private var v: Visualizer? = null
    private var raw = ByteArray(0)

    /** Reads the phone once. Call it from the drawing loop while the curve is on screen. */
    fun read(count: Int) {
        val x = v ?: open() ?: return
        val got = try { x.getWaveForm(raw) == Visualizer.SUCCESS } catch (_: IllegalStateException) { false }
        if (!got) return close()
        levels = spread(raw, x.samplingRate / 1000, count)
    }

    private fun open(): Visualizer? = try {
        Visualizer(0).also {
            it.captureSize = Visualizer.getCaptureSizeRange()[1]
            it.scalingMode = Visualizer.SCALING_MODE_NORMALIZED // the shape of the sound, visible at any volume
            it.enabled = true
            raw = ByteArray(it.captureSize)
            v = it
        }
    } catch (_: RuntimeException) { null }

    fun close() { v?.release(); v = null; if (levels.isNotEmpty()) levels = FloatArray(0) }

    companion object {
        /**
         * wave: the newest bit of sound, 8 bits a step, 128 is silence. The phone can also hand out ready-made pitches, but those smear a
         * single tone over all the lows, so we work them out here, with the ends of the bit faded. Bars go by pitch, 20 Hz to 20 kHz, 45 dB tall.
         */
        fun spread(wave: ByteArray, rate: Int, count: Int): FloatArray {
            val n = wave.size
            val re = DoubleArray(n) { ((wave[it].toInt() and 255) - 128) / 128.0 * (.5 - .5 * cos(2 * PI * it / n)) }
            val im = DoubleArray(n)
            fft(re, im)
            val level = DoubleArray(n / 2) { hypot(re[it], im[it]) * 4 / n }
            val step = rate.toDouble() / n
            return FloatArray(count) { i ->
                val from = 20 * 1000.0.pow(i / count.toDouble()) / step
                val to = 20 * 1000.0.pow((i + 1) / count.toDouble()) / step
                // Down low several bars share one reading, so go smoothly from one to the next; up high take the loudest inside the bar.
                fun at(x: Double): Double { val k = x.toInt().coerceIn(0, n / 2 - 2); val f = (x - k).coerceIn(0.0, 1.0); return level[k] * (1 - f) + level[k + 1] * f }
                var m = at((from + to) / 2)
                for (k in ceil(from).toInt()..min(to.toInt(), n / 2 - 1)) m = max(m, level[k])
                if (m < 1e-4) 0f else ((20 * log10(m) + 45) / 45).toFloat().coerceIn(0f, 1f)
            }
        }

        /** In place; the size is a power of two. */
        private fun fft(re: DoubleArray, im: DoubleArray) {
            val n = re.size
            var j = 0
            for (i in 1 until n) {
                var bit = n shr 1
                while (j and bit != 0) { j = j xor bit; bit = bit shr 1 }
                j = j xor bit
                if (i < j) { val t = re[i]; re[i] = re[j]; re[j] = t; val u = im[i]; im[i] = im[j]; im[j] = u }
            }
            var size = 2
            while (size <= n) {
                for (k in 0 until size / 2) {
                    val c = cos(-2 * PI * k / size); val s = sin(-2 * PI * k / size)
                    for (a in k until n step size) {
                        val b = a + size / 2
                        val x = re[b] * c - im[b] * s; val y = re[b] * s + im[b] * c
                        re[b] = re[a] - x; im[b] = im[a] - y; re[a] += x; im[a] += y
                    }
                }
                size *= 2
            }
        }
    }
}
