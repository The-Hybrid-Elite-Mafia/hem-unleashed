// HEM Unleashed. Copyright (C) 2026 Hybrid Elite Mafia. GPL-3.0-or-later.
package com.hybridelitemafia.unleashed.player

import com.hybridelitemafia.unleashed.player.ui.Over

private fun tip(title: String, vararg lines: Pair<String, String>): (Screens) -> Over = { Over.Facts(title, listOf("No more tips" to { Core.setSetting("look.tips", "0") }, "Got it" to {})) { lines.toList() } }

private val player = tip("The player",
    "First" to "Your music: Menu, then Music folders.",
    "Double arrows" to "Jump a whole album or folder, not just one song.",
    "Under the bar" to "Tap the line with the sound's numbers to see everything it goes through.",
    "Round buttons" to "At the top: lyrics, and everything you can do with this song.",
    "Lower buttons" to "Yours to choose: Menu, then Buttons on the player.")
private val library = tip("The library",
    "Hold" to "Hold an album, artist or playlist, or tap its dots, to queue it, add it or put it on the home screen.",
    "List options" to "Sorting, big covers, and more lists: years, composers, most played, bookmarks.",
    "Buttons on top" to "Choose which lists get one: List options, More lists, Choose the buttons.")
private val eq = tip("The equalizer",
    "Double tap" to "Puts a knob back to its start.",
    "Hold" to "Type a knob's exact value.",
    "Presets" to "One can go with a song, with your headphones, or with a kind of output.")

fun tipFor(at: Place): Pair<String, (Screens) -> Over>? = when (at) {
    Place.Player -> "player" to player
    is Place.Library -> if (at.key == null) "library" to library else null
    Place.Eq -> "eq" to eq
    else -> null
}
