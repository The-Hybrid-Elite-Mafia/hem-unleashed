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
    external fun latencyFrames(engine: Long): Int
    external fun meters(engine: Long, framesNotYetHeard: Long): FloatArray
}
