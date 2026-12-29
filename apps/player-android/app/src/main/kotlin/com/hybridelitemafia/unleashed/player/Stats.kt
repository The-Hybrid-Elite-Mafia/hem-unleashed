// HEM Unleashed. Copyright (C) 2026 Hybrid Elite Mafia. GPL-3.0-or-later.
package com.hybridelitemafia.unleashed.player

import android.view.KeyEvent
import java.time.Instant
import java.time.ZoneId
import java.time.format.DateTimeFormatter

private val stamp = DateTimeFormatter.ofPattern("yyyy-MM-dd HH:mm:ss")
private fun time(seconds: Long, zone: ZoneId) = if (seconds > 0) stamp.format(Instant.ofEpochSecond(seconds).atZone(zone)) else ""

/** Every song with its numbers, for a spreadsheet. The mark in front tells spreadsheets that the letters are UTF-8. */
fun statsTable(songs: List<Song>, zone: ZoneId = ZoneId.systemDefault()): String {
    fun cell(s: String) = if (s.any { it in ",\"\r\n" }) "\"" + s.replace("\"", "\"\"") + "\"" else s
    val o = StringBuilder("\uFEFFTitle,Artist,Album,Plays,Last played,Liked,Stars\r\n")
    for (s in songs.sortedByDescending { it.plays })
        o.append(listOf(s.title, s.artist, s.album, "${s.plays}", time(s.lastPlayed, zone), when (s.liked) { 1 -> "liked"; -1 -> "disliked"; else -> "" }, if (s.stars > 0) "${s.stars}" else "").joinToString(",", transform = ::cell)).append("\r\n")
    return o.toString()
}

/** The last buttons that headphones, cars and keyboards sent. Newest first, kept until the app closes. */
object Buttons {
    private val last = ArrayDeque<Pair<Long, String>>()
    @Synchronized fun add(key: Int, did: String) {
        val name = KeyEvent.keyCodeToString(key).removePrefix("KEYCODE_").lowercase().replace('_', ' ')
        last.addFirst(System.currentTimeMillis() / 1000 to "$name: $did")
        while (last.size > 40) last.removeLast()
    }
    @Synchronized fun lines(): List<Pair<String, String>> = if (last.isEmpty()) listOf("Nothing yet" to "Press a button on your headphones") else last.map { (at, what) -> time(at, ZoneId.systemDefault()).substringAfter(' ') to what }
}
