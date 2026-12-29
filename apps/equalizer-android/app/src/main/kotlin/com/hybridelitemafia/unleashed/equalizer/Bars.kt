// HEM Unleashed. Copyright (C) 2026 Hybrid Elite Mafia. GPL-3.0-or-later.
package com.hybridelitemafia.unleashed.equalizer

import android.media.audiofx.Visualizer
import androidx.compose.runtime.*
import kotlin.math.hypot
import kotlin.math.log10
import kotlin.math.max
import kotlin.math.pow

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
        val got = try { x.getFft(raw) == Visualizer.SUCCESS } catch (_: IllegalStateException) { false }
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
        /** The phone gives pairs of numbers, evenly spaced; the bars are spaced by pitch from 20 Hz to 20 kHz, 45 dB tall. */
        fun spread(fft: ByteArray, rate: Int, count: Int): FloatArray {
            val n = fft.size
            val step = rate.toDouble() / n
            fun size(k: Int) = if (k <= 0) 0.0 else if (k >= n / 2) kotlin.math.abs(fft[1].toDouble()) else hypot(fft[2 * k].toDouble(), fft[2 * k + 1].toDouble())
            return FloatArray(count) { i ->
                val from = 20 * 1000.0.pow(i / count.toDouble()) / step
                val to = 20 * 1000.0.pow((i + 1) / count.toDouble()) / step
                var m = 0.0
                for (k in Math.round(from).toInt()..max(Math.round(from).toInt(), Math.round(to).toInt() - 1)) m = max(m, size(k))
                if (m < 1) 0f else ((20 * log10(m / 128) + 45) / 45).toFloat().coerceIn(0f, 1f)
            }
        }
    }
}
