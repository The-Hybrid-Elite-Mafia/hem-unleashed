// HEM Unleashed. Copyright (C) 2026 Hybrid Elite Mafia. GPL-3.0-or-later.
package com.hybridelitemafia.unleashed.player.ui

import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.PathFillType
import androidx.compose.ui.graphics.SolidColor
import androidx.compose.ui.graphics.StrokeCap
import androidx.compose.ui.graphics.StrokeJoin
import androidx.compose.ui.graphics.vector.ImageVector
import androidx.compose.ui.graphics.vector.addPathNodes
import androidx.compose.ui.unit.dp

/** Our own icons, all on a 24 by 24 grid. */
object Icons {
    private fun solid(name: String, d: String) = ImageVector.Builder(name, 24.dp, 24.dp, 24f, 24f)
        .addPath(addPathNodes(d), PathFillType.NonZero, fill = SolidColor(Color.White)).build()

    private fun line(name: String, d: String) = ImageVector.Builder(name, 24.dp, 24.dp, 24f, 24f)
        .addPath(
            addPathNodes(d), stroke = SolidColor(Color.White), strokeLineWidth = 2f,
            strokeLineCap = StrokeCap.Round, strokeLineJoin = StrokeJoin.Round,
        ).build()

    private const val THUMB = "M2 10h4v11H2zM8 21V10l5-8c2 0 3 1.5 2.5 3.5L14.5 9H20c1.5 0 2.3 1.3 2 2.6l-1.8 7.4c-.3 1.2-1.2 2-2.5 2z"
    private const val THUMB_DOWN = "M22 14h-4V3h4zM16 3v11l-5 8c-2 0-3-1.5-2.5-3.5L9.5 15H4c-1.5 0-2.3-1.3-2-2.6l1.8-7.4C4.1 3.8 5 3 6.3 3z"
    val play = solid("play", "M6 3v18l15-9z")
    val pause = solid("pause", "M5 3h5v18H5zM14 3h5v18h-5z")
    val next = solid("next", "M16 4h3v16h-3zM4 4v16l11-8z")
    val previous = solid("previous", "M5 4h3v16H5zM20 4v16L9 12z")
    val nextGroup = solid("nextGroup", "M18.5 4H21v16h-2.500zM3 4v16l8-8zM11 4v16l7-8z")
    val previousGroup = solid("previousGroup", "M3 4h2.5v16H3zM21 4v16l-8-8zM13 4v16l-7-8z")
    val full = line("full", "M4 9V4h5M15 4h5v5M20 15v5h-5M9 20H4v-5")
    val small = line("small", "M9 4v5H4M20 9h-5V4M15 20v-5h5M4 15h5v5")
    val more = solid("more", "M12 3a2 2 0 1 0 .01 0zM12 10a2 2 0 1 0 .01 0zM12 17a2 2 0 1 0 .01 0z")
    val like = solid("like", THUMB)
    val likeOff = line("likeOff", THUMB)
    val dislike = solid("dislike", THUMB_DOWN)
    val dislikeOff = line("dislikeOff", THUMB_DOWN)
    private const val HEART = "M12 21C7 17.500 3 13.500 3 8.700A5 5 0 0 1 12 6a5 5 0 0 1 9 2.700C21 13.500 17 17.500 12 21z"
    val heart = solid("heart", HEART)
    val brokenHeart = solid("brokenHeart", "M10.600 20C6.500 17 3 13.300 3 8.700A5 5 0 0 1 10.300 4.300L8.800 8.800l3.200 3-2 4.200zM12.600 20.500C17.200 17.200 21 13.400 21 8.700A5 5 0 0 0 12.400 5.400L11.200 8.200l3.300 3.200-2.300 4.700z")
    val lyrics = line("lyrics", "M4 6h16M4 11h11M4 16h14M4 21h8")
    val close = line("close", "M5 5l14 14M19 5L5 19")
    val back = line("back", "M15 5l-7 7 7 7")
    val forward = line("forward", "M9 5l7 7-7 7")
    val search = line("search", "M10.5 4a6.5 6.5 0 1 0 .01 0zM15.5 15.5L21 21")
    val plus = line("plus", "M12 5v14M5 12h14")
    val check = line("check", "M5 12.5l5 5L19 7")
    val lock = line("lock", "M6 11h12v9H6zM8.5 11V7.5a3.5 3.5 0 0 1 7 0V11")
    val folder = line("folder", "M3 6h6l2 2.500h10V19H3z")
    val shuffle = line("shuffle", "M3 7h4l10 10h4M18 14l3 3-3 3M3 17h4l3-3M14 10l3-3h4M18 4l3 3-3 3")
    val repeat = line("repeat", "M4 11V9a3 3 0 0 1 3-3h13M17 3l3 3-3 3M20 13v2a3 3 0 0 1-3 3H4M7 21l-3-3 3-3")
    val moon = line("moon", "M20 14.500A8.500 8.500 0 1 1 9.500 4a7 7 0 0 0 10.500 10.500z")
    val wave = line("wave", "M3 12h2l2-6 4 13 4-15 3 8h3")
    val note = solid("note", "M9 4l11-2v14.500a3.500 3.500 0 1 1-2.500-3.300V7L11.500 8.200v10.300A3.500 3.500 0 1 1 9 15.200z")
}
