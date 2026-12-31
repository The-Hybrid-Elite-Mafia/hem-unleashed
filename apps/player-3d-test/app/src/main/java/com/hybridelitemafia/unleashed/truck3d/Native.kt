// HEM Unleashed. Copyright (C) 2026 Hybrid Elite Mafia. GPL-3.0-or-later.
package com.hybridelitemafia.unleashed.truck3d

import android.content.res.AssetManager
import android.view.Surface

object Native {
    init { System.loadLibrary("hemtruck") }
    @JvmStatic external fun start(assets: AssetManager)
    @JvmStatic external fun surface(s: Surface?)
    @JvmStatic external fun drag(dx: Float, dy: Float)
    @JvmStatic external fun pinch(by: Float)
    @JvmStatic external fun speed(full: Boolean, hot: Boolean)
    @JvmStatic external fun beat()
    @JvmStatic external fun song(fd: Int, name: String)
    @JvmStatic external fun pause()
    @JvmStatic external fun resume()
    @JvmStatic external fun numbers(out: FloatArray)
    @JvmStatic external fun error(): String
}
