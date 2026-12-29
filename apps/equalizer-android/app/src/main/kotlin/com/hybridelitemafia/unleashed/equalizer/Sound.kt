// HEM Unleashed. Copyright (C) 2026 Hybrid Elite Mafia. GPL-3.0-or-later.
package com.hybridelitemafia.unleashed.equalizer

import androidx.compose.runtime.Immutable
import kotlin.math.pow

/** The curve maths and built-in presets, in C++ (engine/dsp). */
object Native {
    init { System.loadLibrary("equalizer") }
    external fun curve(sound: DoubleArray, hz: DoubleArray): DoubleArray
    external fun presetNames(): Array<String>
    external fun preset(i: Int): DoubleArray
}

/** Same order as FilterType and Side in settings.h. */
val Shapes = listOf("Low pass", "High pass", "Band pass", "Peak", "Low shelf", "High shelf")
val Sides = listOf("L+R", "Left", "Right")

@Immutable
data class Band(val shape: Int = 3, val side: Int = 0, val on: Boolean = true, val hz: Double = 1000.0, val db: Double = 0.0, val q: Double = 1.5) {
    val hasGain get() = shape >= 3
}

/** One whole equalizer sound: what a preset holds. */
@Immutable
data class Sound(
    val parametric: Boolean = false, val preamp: Double = 0.0,
    val toneOn: Boolean = true, val bass: Double = 0.0, val bassHz: Double = 90.0, val bassQ: Double = .8,
    val treble: Double = 0.0, val trebleHz: Double = 10000.0, val trebleQ: Double = .6, val trim: Boolean = true,
    val sliders: List<Pair<Double, Double>> = List(10) { 31.25 * 2.0.pow(it) to 0.0 }, val bands: List<Band> = emptyList(),
) {
    fun pack(): DoubleArray = buildList {
        fun put(v: Boolean) = add(if (v) 1.0 else 0.0)
        put(parametric); add(preamp); put(toneOn)
        add(bass); add(bassHz); add(bassQ); add(treble); add(trebleHz); add(trebleQ); put(trim)
        add(sliders.size.toDouble()); sliders.forEach { add(it.first); add(it.second) }
        add(bands.size.toDouble())
        bands.forEach { add(it.shape.toDouble()); add(it.side.toDouble()); put(it.on); add(it.hz); add(it.db); add(it.q) }
    }.toDoubleArray()

    /** The real curve, evenly spread by pitch from 20 Hz to 20 kHz, louder ear at each point. */
    fun picture(points: Int = 200): FloatArray {
        val v = Native.curve(pack(), DoubleArray(points) { 20 * 1000.0.pow(it / (points - 1.0)) })
        return FloatArray(points) { val l = v[1 + it]; val r = v[1 + points + it]; (if (kotlin.math.abs(l) >= kotlin.math.abs(r)) l else r).toFloat() }
    }

    companion object {
        fun unpack(v: DoubleArray): Sound {
            var at = 0
            fun next() = v[at++]
            fun flag() = next() != 0.0
            return Sound(flag(), next(), flag(), next(), next(), next(), next(), next(), next(), flag(),
                List(next().toInt()) { next() to next() }, List(next().toInt()) { Band(next().toInt(), next().toInt(), flag(), next(), next(), next()) })
        }
        fun builtIn(i: Int) = unpack(Native.preset(i))
    }
}

/** The compressor's knobs, in the ranges engine/dsp uses. */
@Immutable
data class Squeeze(
    val on: Boolean = false, val threshold: Double = -24.0, val ratio: Double = 4.0, val gain: Double = 0.0, val attack: Double = 2.5, val release: Double = 60.0,
    val hz: Double = 20000.0, val knee: Double = 6.0, val gate: Double = -90.0, val expand: Double = 1.0,
)
