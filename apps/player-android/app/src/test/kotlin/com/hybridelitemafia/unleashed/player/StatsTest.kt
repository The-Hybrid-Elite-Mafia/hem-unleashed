// HEM Unleashed. Copyright (C) 2026 Hybrid Elite Mafia. GPL-3.0-or-later.
package com.hybridelitemafia.unleashed.player

import org.junit.Assert.assertEquals
import org.junit.Test
import java.time.ZoneOffset

class StatsTest {
    private fun song(title: String, plays: Int, liked: Int = 0, stars: Int = 0, last: Long = 0) =
        Song(1, title, "Some, one", "", "", "", "", 0, 0, 0, 1000, "WAV", liked, stars, plays, 0, 0, 0, 0, 0, last, "", "", "", "", "", false)

    @Test fun table() = assertEquals(
        "\uFEFFTitle,Artist,Album,Plays,Last played,Liked,Stars\r\n" +
            "\"The \"\"big\"\" one\",\"Some, one\",,12,2023-11-14 22:13:20,liked,5\r\n" +
            "Quiet é,\"Some, one\",,0,,,\r\n",
        statsTable(listOf(song("Quiet é", 0), song("The \"big\" one", 12, 1, 5, 1_700_000_000)), ZoneOffset.UTC))
}
