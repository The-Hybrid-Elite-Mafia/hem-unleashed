// HEM Unleashed. Copyright (C) 2026 Hybrid Elite Mafia. GPL-3.0-or-later.
package com.hybridelitemafia.unleashed.equalizer.ui

import androidx.compose.runtime.Immutable
import androidx.compose.runtime.staticCompositionLocalOf
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.text.TextStyle
import androidx.compose.ui.text.font.Font
import androidx.compose.ui.text.font.FontFamily
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.unit.TextUnit
import androidx.compose.ui.unit.sp
import com.hybridelitemafia.unleashed.equalizer.R

/** Every color a skin can change. */
@Immutable
data class Skin(
    val page: Color = Color(0xFF0B0D10),
    val bar: Color = Color(0xFF0F1216),
    val panel: Color = Color(0xFF161A20),
    val raised: Color = Color(0xFF1C232D),
    val well: Color = Color(0xFF05070A),
    val line: Color = Color(0xFF2A303C),
    val edge: Color = Color(0xFF3A424F),
    val idle: Color = Color(0xFF4A5464),
    val text: Color = Color(0xFFEEF2F6),
    val soft: Color = Color(0xFFAEB8C4),
    val accent: Color = Color(0xFF19E6FF),
    val onAccent: Color = Color(0xFF0B0D10),
    val warm: Color = Color(0xFFFF9D1C),
    val alarm: Color = Color(0xFFFF5B52),
    val good: Color = Color(0xFF3EDC78),
    val meter: Color = Color(0xFF1C5560),
    val light: Boolean = false,
)

val DarkSkin = Skin()
val LightSkin = Skin(
    page = Color(0xFFF2F4F7), bar = Color(0xFFE6EAEF), panel = Color(0xFFFFFFFF), raised = Color(0xFFDDE4EC),
    well = Color(0xFFE3E8EE), line = Color(0xFFD0D7E0), edge = Color(0xFFB4BECA), idle = Color(0xFF98A4B3),
    text = Color(0xFF12161C), soft = Color(0xFF4A5563), accent = Color(0xFF007B86), onAccent = Color(0xFFFFFFFF),
    warm = Color(0xFFB35300), alarm = Color(0xFFC4281F), good = Color(0xFF157F3D), meter = Color(0xFF9CCDD3), light = true,
)
val LocalSkin = staticCompositionLocalOf { DarkSkin }

val Body = FontFamily(
    Font(R.font.saira_regular, FontWeight.Normal), Font(R.font.saira_medium, FontWeight.Medium),
    Font(R.font.saira_semibold, FontWeight.SemiBold), Font(R.font.saira_bold, FontWeight.Bold),
)
val Display = FontFamily(
    Font(R.font.saira_semi_semibold, FontWeight.SemiBold), Font(R.font.saira_semi_bold, FontWeight.Bold),
    Font(R.font.saira_semi_extrabold, FontWeight.ExtraBold),
)

fun body(size: Int, color: Color, weight: FontWeight = FontWeight.Normal, line: TextUnit = TextUnit.Unspecified) =
    TextStyle(fontFamily = Body, fontSize = size.sp, color = color, fontWeight = weight, lineHeight = line)

fun display(size: Int, color: Color, weight: FontWeight = FontWeight.Bold) =
    TextStyle(fontFamily = Display, fontSize = size.sp, color = color, fontWeight = weight)
