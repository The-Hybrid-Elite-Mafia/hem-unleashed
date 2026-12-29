// HEM Unleashed. Copyright (C) 2026 Hybrid Elite Mafia. GPL-3.0-or-later.
package com.hybridelitemafia.unleashed.equalizer

import org.junit.Assert.*
import org.junit.Test
import kotlin.math.*

class BarsTest {
    private fun tone(hz: Double, loud: Double = 1.0) = ByteArray(1024) { (128 + 127 * loud * sin(2 * PI * hz * it / 48000)).roundToInt().toByte() }
    private fun bar(hz: Double) = (ln(hz / 20) / ln(1000.0) * 48).toInt()
    @Test fun a_tone_lights_its_own_bar_and_not_the_rest() = listOf(200.0, 1000.0, 3000.0, 9000.0).forEach { hz ->
        val b = Bars.spread(tone(hz), 48000, 48)
        assertTrue("$hz: ${b[bar(hz)]}", b[bar(hz)] > .9f)
        assertTrue("$hz: far bars stay dark", b.indices.filter { abs(it - bar(hz)) > 12 }.all { b[it] < .12f })
    }
    @Test fun half_as_loud_is_6_dB_lower() = assertEquals(6.02 / 45, (Bars.spread(tone(1000.0), 48000, 48)[bar(1000.0)] - Bars.spread(tone(1000.0, .5), 48000, 48)[bar(1000.0)]).toDouble(), .01)
    @Test fun silence_is_dark() = assertTrue(Bars.spread(ByteArray(1024) { -128 }, 48000, 48).all { it == 0f })
}
