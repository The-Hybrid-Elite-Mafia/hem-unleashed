// HEM Unleashed. Copyright (C) 2026 Hybrid Elite Mafia. GPL-3.0-or-later.
package com.hybridelitemafia.unleashed.player

import android.app.PendingIntent
import android.appwidget.AppWidgetManager
import android.appwidget.AppWidgetProvider
import android.content.ComponentName
import android.content.Context
import android.content.res.Configuration
import android.graphics.Bitmap
import android.os.Build
import android.os.Bundle
import android.util.SizeF
import android.view.View
import android.widget.RemoteViews
import androidx.compose.ui.graphics.toArgb
import com.hybridelitemafia.unleashed.player.ui.DarkSkin
import com.hybridelitemafia.unleashed.player.ui.LightSkin

/** The player on the home screen. It takes the shape that fits the size the listener gives it. */
class HemWidget : AppWidgetProvider() {
    override fun onUpdate(c: Context, m: AppWidgetManager, ids: IntArray) = later(c)
    override fun onAppWidgetOptionsChanged(c: Context, m: AppWidgetManager, id: Int, o: Bundle) = later(c)
    private fun later(c: Context) {
        val wait = goAsync()
        Core.start(c)
        Core.whenReady {
            try {
                val s = Core.song
                draw(c, if (s != null) Core.io { Core.cover(s.id.toString(), small = false) } else null)
            } finally { wait.finish() }
        }
    }

    companion object {
        fun draw(c: Context, cover: Bitmap?) {
            val m = AppWidgetManager.getInstance(c) ?: return // some devices have no home screen
            val small = cover?.let { val k = (if (Core.on("widget.full")) 720f else 360f) / maxOf(it.width, it.height); if (k < 1) Bitmap.createScaledBitmap(it, maxOf(1, (it.width * k).toInt()), maxOf(1, (it.height * k).toInt()), true) else it }
            val big = if (Core.on("widget.full")) R.layout.widget_cover else R.layout.widget_tall
            for (id in m.getAppWidgetIds(ComponentName(c, HemWidget::class.java))) {
                val v = if (Build.VERSION.SDK_INT >= 31) RemoteViews(mapOf(SizeF(110f, 50f) to view(c, R.layout.widget_small, null), SizeF(250f, 50f) to view(c, R.layout.widget_row, small), SizeF(250f, 108f) to view(c, R.layout.widget_wide, small), SizeF(150f, 180f) to view(c, big, small)))
                else m.getAppWidgetOptions(id).let { o ->
                    val w = o.getInt(AppWidgetManager.OPTION_APPWIDGET_MIN_WIDTH); val h = o.getInt(AppWidgetManager.OPTION_APPWIDGET_MAX_HEIGHT)
                    if (h >= 180 && w >= 150) view(c, big, small) else if (h >= 108 && w >= 250) view(c, R.layout.widget_wide, small) else if (w >= 250 || w == 0) view(c, R.layout.widget_row, small) else view(c, R.layout.widget_small, null)
                }
                m.updateAppWidget(id, v)
            }
        }
        fun view(c: Context, layout: Int, cover: Bitmap?) = RemoteViews(c.packageName, layout).apply {
            val dark = c.resources.configuration.uiMode and Configuration.UI_MODE_NIGHT_MASK == Configuration.UI_MODE_NIGHT_YES
            val s = if (Core.num("widget.style") == 1 || (Core.num("widget.style") == 2 && !dark)) LightSkin else DarkSkin
            val words = if (layout == R.layout.widget_cover) DarkSkin else s // on the dark shade over the cover
            val n = Core.now
            val corner = Core.num("widget.corner").coerceIn(0, 2)
            setImageViewResource(R.id.w_back, intArrayOf(R.drawable.widget_back_square, R.drawable.widget_back, R.drawable.widget_back_round)[corner])
            if (Build.VERSION.SDK_INT >= 31) setViewOutlinePreferredRadius(R.id.w_all, floatArrayOf(4f, 20f, 34f)[corner], android.util.TypedValue.COMPLEX_UNIT_DIP) // cuts the cover too
            fun lettered(t: String): CharSequence = listOf(null, "sans-serif-condensed", "serif", "monospace")[Core.num("widget.letters").coerceIn(0, 3)]?.let { f -> android.text.SpannableString(t).apply { setSpan(android.text.style.TypefaceSpan(f), 0, length, 0) } } ?: t
            setInt(R.id.w_back, "setColorFilter", s.panel.toArgb())
            setInt(R.id.w_back, "setImageAlpha", 255 - Core.num("widget.clear") * 255 / 100)
            setTextViewText(R.id.w_title, lettered(n.streamTitle.ifEmpty { Core.song?.title ?: "Nothing playing" }))
            setTextViewText(R.id.w_artist, lettered(Core.song?.artist ?: ""))
            setTextColor(R.id.w_title, words.text.toArgb()); setTextColor(R.id.w_artist, words.soft.toArgb())
            if (layout != R.layout.widget_small) {
                if (cover != null) { setImageViewBitmap(R.id.w_cover, cover); setInt(R.id.w_cover, "setColorFilter", 0) }
                else { setImageViewResource(R.id.w_cover, R.drawable.ic_note); setInt(R.id.w_cover, "setColorFilter", s.idle.toArgb()) }
            }
            setImageViewResource(R.id.w_play, if (n.sounding) R.drawable.ic_pause else R.drawable.ic_play)
            setContentDescription(R.id.w_play, if (n.sounding) "Pause" else "Play")
            setInt(R.id.w_play, "setColorFilter", DarkSkin.text.toArgb()) // on metal, which is dark in every style
            setInt(R.id.w_prev, "setColorFilter", DarkSkin.text.toArgb()); setInt(R.id.w_next, "setColorFilter", DarkSkin.text.toArgb())
            // What the buttons beside play do.
            val keys = Core.num("widget.keys")
            setViewVisibility(R.id.w_prev, if (keys == 3) View.GONE else View.VISIBLE); setViewVisibility(R.id.w_next, if (keys == 3) View.GONE else View.VISIBLE)
            setImageViewResource(R.id.w_prev, when (keys) { 1 -> R.drawable.ic_previous_list; 2 -> R.drawable.ic_back10; else -> R.drawable.ic_previous }); setImageViewResource(R.id.w_next, when (keys) { 1 -> R.drawable.ic_next_list; 2 -> R.drawable.ic_forward10; else -> R.drawable.ic_next })
            val names = listOf("Previous song" to "Next song", "Previous album or folder" to "Next album or folder", "Back 10 seconds" to "Forward 10 seconds")[keys.coerceIn(0, 2)]
            setContentDescription(R.id.w_prev, names.first); setContentDescription(R.id.w_next, names.second)
            setOnClickPendingIntent(R.id.w_prev, when (keys) { 1 -> PlayerService.press(c, "previousList"); 2 -> PlayerService.press(c, "extra", 6); else -> PlayerService.press(c, "previous") })
            setOnClickPendingIntent(R.id.w_play, PlayerService.press(c, "toggle"))
            setOnClickPendingIntent(R.id.w_next, when (keys) { 1 -> PlayerService.press(c, "nextList"); 2 -> PlayerService.press(c, "extra", 7); else -> PlayerService.press(c, "next") })
            setOnClickPendingIntent(R.id.w_all, PendingIntent.getActivity(c, 0, Core.open(c), PendingIntent.FLAG_IMMUTABLE))
            val size = Core.num("widget.text").coerceIn(0, 2)
            setTextViewTextSize(R.id.w_title, android.util.TypedValue.COMPLEX_UNIT_SP, floatArrayOf(14f, 16f, 19f)[size]); setTextViewTextSize(R.id.w_artist, android.util.TypedValue.COMPLEX_UNIT_SP, floatArrayOf(12f, 13f, 15f)[size])
            setViewVisibility(R.id.w_artist, if (Core.song?.artist.isNullOrEmpty() || !Core.on("widget.artist")) View.GONE else View.VISIBLE)
        }
    }
}
