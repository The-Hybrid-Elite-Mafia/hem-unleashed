// HEM Unleashed. Copyright (C) 2026 Hybrid Elite Mafia. GPL-3.0-or-later.
package com.hybridelitemafia.unleashed.equalizer

import android.media.audiofx.DynamicsProcessing
import kotlin.math.abs
import kotlin.math.log10
import kotlin.math.min
import kotlin.math.pow
import kotlin.math.sqrt

/** Everything that shapes one app's sound, worked out and ready to load. */
data class Shape(val sound: Sound, val squeeze: Squeeze, val limiter: Boolean, val balance: Double, val room: Room)

/**
 * A preset turns the music down so its boosts have room. keep is how much of that to keep (0 to 1).
 * spare is how far the phone's own volume already sits under full, in dB: that much is room we get for free.
 */
data class Room(val keep: Double = .5, val spare: Double = 0.0) {
    fun gain(preamp: Double) = if (preamp >= 0) preamp else min(0.0, preamp * keep + spare)
}

/** Our curve in the phone's own filter, on one app's sound, or on everything the phone plays (session 0). Nothing is recorded or replayed. */
class DirectEq(val session: Int, detail: Detail) {
    val points: Int
    /** Frame length asked for, in thousandths of a second. */
    val frame = detail.frame
    private val top: FloatArray
    private val middle: DoubleArray
    private val fx: DynamicsProcessing
    private val sent = Array(2) { FloatArray(0) }
    private var last: Shape? = null

    init {
        var made: DynamicsProcessing? = null
        var n = 0
        var why = "This phone refuses it."
        for (k in detail.points) {  // some phones refuse many points
            try { made = open(k, detail.frame); n = k; break } catch (e: RuntimeException) { why = e.message ?: why }
        }
        fx = made ?: throw IllegalStateException(why)
        points = n
        top = FloatArray(n) { (20 * 1000.0.pow((it + 1.0) / n)).toFloat() }
        // Each point holds from the last edge up to its own, so ask for the curve in the middle.
        middle = DoubleArray(n) { sqrt((if (it == 0) 20.0 else top[it - 1].toDouble()) * top[it]) }
    }

    private fun open(n: Int, frame: Float): DynamicsProcessing {
        val c = DynamicsProcessing.Config.Builder(DynamicsProcessing.VARIANT_FAVOR_FREQUENCY_RESOLUTION, 2, true, n, true, 2, false, 0, true)
            .setPreferredFrameDuration(frame).build()
        val e = DynamicsProcessing(1000, session, c)
        if (!e.hasControl()) { e.release(); throw IllegalStateException("Another equalizer app is holding the sound.") }
        return e
    }

    /** Sends only what changed, so a turning knob stays smooth. False if the phone did not take it; read back, not assumed. */
    fun load(x: Shape): Boolean {
        val old = last
        if (x == old) return true
        last = null
        val v = Native.curve(x.sound.pack(), middle)
        val gain = x.room.gain(v[0])
        for (ear in 0..1) {
            val want = FloatArray(points) { v[1 + ear * points + it].toFloat() }
            val had = sent[ear]
            if (had.isEmpty()) {
                fx.setPreEqByChannelIndex(ear, DynamicsProcessing.Eq(true, true, points).also { q -> want.forEachIndexed { i, d -> q.setBand(i, DynamicsProcessing.EqBand(true, top[i], d)) } })
            } else for (i in 0 until points) if (abs(want[i] - had[i]) > .005f) fx.setPreEqBandByChannelIndex(ear, i, DynamicsProcessing.EqBand(true, top[i], want[i]))
            sent[ear] = want
            // Balance turns the other side down, all the way to silence at the end.
            val cut = if (ear == 0) x.balance else -x.balance
            fx.setInputGainbyChannel(ear, (gain + if (cut <= 0) 0.0 else if (cut >= 1) -120.0 else 20 * log10(1 - cut)).toFloat())
        }
        if (old?.squeeze != x.squeeze) fx.setMbcAllChannelsTo(squeezer(x.squeeze))
        val roof = roof(x.room.spare)
        if (old?.limiter != x.limiter || roof != roof(old.room.spare)) fx.setLimiterAllChannelsTo(DynamicsProcessing.Limiter(true, x.limiter, 0, 1f, 60f, 50f, roof, 0f))
        last = x
        val i = points / 2
        return abs(fx.getPreEqBandByChannelIndex(0, i).gain - sent[0][i]) < .1f && fx.getLimiterByChannelIndex(0).isEnabled == x.limiter
    }

    /**
     * Where the limiter starts. The phone's limiter goes by average level, and a pure tone peaks 3 dB over its average.
     * On one app's sound the phone turns its volume down after us, so the free room lies above; on everything it does so before us.
     */
    private fun roof(spare: Double) = (-3.6 + if (session != 0) spare else 0.0).toFloat()

    /** Works on everything below its Frequency knob; sound above that passes untouched. */
    private fun squeezer(c: Squeeze) = DynamicsProcessing.Mbc(true, c.on, 2).also {
        it.setBand(0, DynamicsProcessing.MbcBand(true, c.hz.toFloat(), c.attack.toFloat(), c.release.toFloat(), c.ratio.toFloat(), c.threshold.toFloat(),
            c.knee.toFloat(), c.gate.toFloat(), c.expand.toFloat(), 0f, c.gain.toFloat()))
        it.setBand(1, DynamicsProcessing.MbcBand(true, 24000f, 3f, 80f, 1f, 0f, 0f, -90f, 1f, 0f, if (c.hz >= 19999) c.gain.toFloat() else 0f))
    }

    fun power(on: Boolean) { if (fx.enabled != on) fx.enabled = on }
    fun held() = fx.hasControl()
    fun release() = fx.release()
}

/** How finely the curve is drawn. Finer follows the lowest bass better, but adds delay and work. */
enum class Detail(val title: String, val detail: String, val frame: Float, val points: IntArray) {
    Quick("Quick", "Least delay. Best for video.", 40f, intArrayOf(96, 48, 31, 15)),
    Normal("Normal", "Follows the bass better, with a little more delay.", 80f, intArrayOf(96, 48, 31, 15)),
    Fine("Fine", "Closest to the drawn curve. Most delay and battery.", 160f, intArrayOf(160, 96, 48, 31, 15)),
    Simple("Simple", "For phones where the others make no difference or sound broken.", 20f, intArrayOf(31, 15)),
}
