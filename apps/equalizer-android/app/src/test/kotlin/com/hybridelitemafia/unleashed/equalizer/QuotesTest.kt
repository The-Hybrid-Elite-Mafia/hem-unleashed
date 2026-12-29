// HEM Unleashed. Copyright (C) 2026 Hybrid Elite Mafia. GPL-3.0-or-later.
package com.hybridelitemafia.unleashed.equalizer

import org.junit.Assert.*
import org.junit.Test
import java.time.LocalDate

class QuotesTest {
    private val first = LocalDate.of(2026, 12, 29)
    @Test fun the_owners_line_is_the_first_day() = assertEquals("My scars don't fade. They learn to sing.", Quotes.of(first, first))
    @Test fun a_new_line_every_day_and_all_of_them_come_by() = assertEquals(Quotes.all, Quotes.all.indices.map { Quotes.of(first, first.plusDays(it.toLong())) })
    @Test fun it_starts_over_and_a_clock_set_back_does_no_harm() {
        assertEquals(Quotes.all[0], Quotes.of(first, first.plusDays(Quotes.all.size.toLong())))
        assertEquals(Quotes.all.last(), Quotes.of(first, first.minusDays(1)))
    }
    @Test fun every_line_is_there_once_and_short() { assertEquals(Quotes.all.size, Quotes.all.toSet().size); assertTrue(Quotes.all.all { it.length in 10..70 }) }
}
