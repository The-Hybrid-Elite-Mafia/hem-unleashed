// HEM Unleashed. GPL-3.0-or-later.
package com.hybridelitemafia.unleashed.soundtest

import java.nio.ByteBuffer

/** The C++ sound engine. */
object Native {
    init { System.loadLibrary("soundtest") }
    external fun create(rate: Int): Long
    external fun destroy(engine: Long)
    external fun process(engine: Long, interleavedStereo: ByteBuffer, frames: Int)
    external fun presetNames(): Array<String>
    external fun set(engine: Long, on: Boolean, preset: Int)
    /** Preamp in dB, then the preset's whole curve (EQ, bass and treble) in dB at each of these pitches. */
    external fun curve(preset: Int, hz: FloatArray): FloatArray
    external fun latencyFrames(engine: Long): Int
    external fun meters(engine: Long, framesNotYetHeard: Long): FloatArray
}
