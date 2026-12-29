// HEM Unleashed. Copyright (C) 2026 Hybrid Elite Mafia. GPL-3.0-or-later.
package com.hybridelitemafia.unleashed.equalizer

import androidx.compose.runtime.Immutable
import kotlin.math.abs
import kotlin.math.pow

/** The curve maths, presets, preset files and headphone list, in C++ (engine/dsp). Words travel as UTF-8. */
object Native {
    init { System.loadLibrary("equalizer") }
    external fun curve(sound: DoubleArray, hz: DoubleArray): DoubleArray
    private external fun presetNames(): Array<ByteArray>
    external fun preset(i: Int): DoubleArray
    external fun clean(sound: DoubleArray): DoubleArray
    external fun layout(count: Int): DoubleArray
    private external fun write(names: Array<ByteArray>, sounds: Array<DoubleArray>): ByteArray
    private external fun read(file: ByteArray, name: ByteArray): Array<Any>?
    external fun phonesLoad(file: ByteArray): Int
    private external fun phonesFind(what: ByteArray, device: Boolean): Array<ByteArray>
    external fun phonesUse(i: Int, sliders: Boolean): DoubleArray

    val builtIns by lazy { presetNames().mapIndexed { i, n -> Preset(String(n), Sound.unpack(preset(i)), false) } }
    fun save(p: List<Preset>): ByteArray = write(Array(p.size) { p[it].name.toByteArray() }, Array(p.size) { p[it].sound.pack() })
    /** Null if it is not a preset file. */
    fun open(file: ByteArray, name: String): List<Preset>? = read(file, name.toByteArray())?.let { r ->
        List(r.size / 2) { Preset(String(r[2 * it] as ByteArray), Sound.unpack(r[2 * it + 1] as DoubleArray), true) }
    }
    fun phones(what: String, device: Boolean) = phonesFind(what.toByteArray(), device).map { l -> String(l).split("\t").let { Phone(it[0].toInt(), it[1], it[2], it[3]) } }
}

data class Phone(val id: Int, val name: String, val by: String, val rig: String)
@Immutable
data class Preset(val name: String, val sound: Sound, val mine: Boolean)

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
    val treble: Double = 0.0, val trebleHz: Double = 10000.0, val trebleQ: Double = .6,
    /** Overlapping bands never push louder than the highest single one. */
    val trim: Boolean = true,
    /** Overlapping sliders or bands add up, instead of following the strongest. */
    val slidersAdd: Boolean = false, val bandsAdd: Boolean = true,
    val sliders: List<Pair<Double, Double>> = List(10) { 31.25 * 2.0.pow(it) to 0.0 }, val bands: List<Band> = emptyList(),
) {
    fun pack(): DoubleArray = buildList {
        fun put(v: Boolean) = add(if (v) 1.0 else 0.0)
        put(parametric); add(preamp); put(toneOn)
        add(bass); add(bassHz); add(bassQ); add(treble); add(trebleHz); add(trebleQ); put(trim); put(slidersAdd); put(bandsAdd)
        add(sliders.size.toDouble()); sliders.forEach { add(it.first); add(it.second) }
        add(bands.size.toDouble())
        bands.forEach { add(it.shape.toDouble()); add(it.side.toDouble()); put(it.on); add(it.hz); add(it.db); add(it.q) }
    }.toDoubleArray()

    /** The real curve, evenly spread by pitch from 20 Hz to 20 kHz, louder ear at each point. */
    fun picture(points: Int = 200): FloatArray {
        val v = Native.curve(pack(), DoubleArray(points) { 20 * 1000.0.pow(it / (points - 1.0)) })
        return FloatArray(points) { val l = v[1 + it]; val r = v[1 + points + it]; (if (abs(l) >= abs(r)) l else r).toFloat() }
    }

    /** The same curve on other slider pitches, read off where the new sliders sit. */
    fun withSliders(hz: DoubleArray): Sound {
        val v = Native.curve(copy(parametric = false, toneOn = false, trim = false).pack(), hz)
        val flat = sliders.all { it.second == 0.0 }
        return copy(sliders = hz.mapIndexed { i, f -> f to if (flat) 0.0 else Math.round(v[1 + i].coerceIn(-15.0, 15.0) * 10) / 10.0 })
    }

    companion object {
        fun unpack(v: DoubleArray): Sound {
            var at = 0
            fun next() = v[at++]
            fun flag() = next() != 0.0
            return Sound(flag(), next(), flag(), next(), next(), next(), next(), next(), next(), flag(), flag(), flag(),
                List(next().toInt()) { next() to next() }, List(next().toInt()) { Band(next().toInt(), next().toInt(), flag(), next(), next(), next()) })
        }
    }
}

/** The compressor's knobs, in the ranges engine/dsp uses. */
@Immutable
data class Squeeze(
    val on: Boolean = false, val threshold: Double = -24.0, val ratio: Double = 4.0, val gain: Double = 0.0, val attack: Double = 2.5, val release: Double = 60.0,
    val hz: Double = 20000.0, val knee: Double = 6.0, val gate: Double = -90.0, val expand: Double = 1.0,
)
