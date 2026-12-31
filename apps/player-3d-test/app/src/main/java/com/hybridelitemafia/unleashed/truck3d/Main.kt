// HEM Unleashed. Copyright (C) 2026 Hybrid Elite Mafia. GPL-3.0-or-later.
package com.hybridelitemafia.unleashed.truck3d

import android.annotation.SuppressLint
import android.app.Activity
import android.app.AlertDialog
import android.content.ActivityNotFoundException
import android.content.BroadcastReceiver
import android.content.Context
import android.content.Intent
import android.content.IntentFilter
import android.graphics.Color
import android.graphics.drawable.GradientDrawable
import android.graphics.drawable.RippleDrawable
import android.content.res.ColorStateList
import android.media.AudioAttributes
import android.media.AudioFocusRequest
import android.media.AudioManager
import android.net.Uri
import android.os.Build
import android.os.Bundle
import android.os.Handler
import android.os.Looper
import android.os.PowerManager
import android.provider.OpenableColumns
import android.view.Gravity
import android.view.MotionEvent
import android.view.ScaleGestureDetector
import android.view.SurfaceHolder
import android.view.SurfaceView
import android.view.View
import android.view.WindowInsets
import android.view.WindowInsetsController
import android.view.WindowManager
import android.widget.Button
import android.widget.FrameLayout
import android.widget.LinearLayout
import android.widget.TextView
import android.widget.Toast

/** One truck, one song, and the measured numbers. */
class Main : Activity(), SurfaceHolder.Callback {
    private val hand = Handler(Looper.getMainLooper())
    private val v = FloatArray(12)
    private lateinit var numbers: TextView
    private lateinit var title: TextView
    private lateinit var play: Button
    private lateinit var speed: Button
    private lateinit var audio: AudioManager
    private var full = false
    private var started = false
    private var wants = false // the owner pressed play
    private val focus by lazy {
        AudioFocusRequest.Builder(AudioManager.AUDIOFOCUS_GAIN).setAudioAttributes(AudioAttributes.Builder().setUsage(AudioAttributes.USAGE_MEDIA).setContentType(AudioAttributes.CONTENT_TYPE_MUSIC).build())
            .setOnAudioFocusChangeListener({ if (it < 0) stop() }, hand).build()
    }
    private val unplugged = object : BroadcastReceiver() { override fun onReceive(c: Context, i: Intent) = stop() }
    private val tick = object : Runnable { override fun run() { show(); hand.postDelayed(this, 250) } }

    @SuppressLint("ClickableViewAccessibility")
    override fun onCreate(b: Bundle?) {
        super.onCreate(b)
        audio = getSystemService(AudioManager::class.java)
        volumeControlStream = AudioManager.STREAM_MUSIC
        Native.start(applicationContext.assets)
        window.addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON)
        if (Build.VERSION.SDK_INT >= 28) window.attributes = window.attributes.apply { layoutInDisplayCutoutMode = WindowManager.LayoutParams.LAYOUT_IN_DISPLAY_CUTOUT_MODE_SHORT_EDGES }
        val d = resources.displayMetrics.density
        fun dp(x: Int) = (x * d).toInt()

        val picture = SurfaceView(this).apply { holder.addCallback(this@Main); contentDescription = getString(R.string.app) }
        val zoom = ScaleGestureDetector(this, object : ScaleGestureDetector.SimpleOnScaleGestureListener() {
            override fun onScale(s: ScaleGestureDetector): Boolean { Native.pinch(s.scaleFactor); return true }
        }).apply { isQuickScaleEnabled = false }
        var finger = -1; var x = 0f; var y = 0f
        picture.setOnTouchListener { p, e ->
            zoom.onTouchEvent(e)
            when (e.actionMasked) {
                MotionEvent.ACTION_DOWN -> { finger = e.getPointerId(0); x = e.x; y = e.y; Native.drag(0f, 0f) }
                MotionEvent.ACTION_MOVE -> {
                    val i = e.findPointerIndex(finger)
                    if (i >= 0) { val tall = minOf(p.width, p.height).coerceAtLeast(1).toFloat(); if (e.pointerCount == 1) Native.drag((e.getX(i) - x) / tall, (e.getY(i) - y) / tall); x = e.getX(i); y = e.getY(i) }
                }
                MotionEvent.ACTION_POINTER_UP -> { val i = if (e.actionIndex == 0) 1 else 0; finger = e.getPointerId(i); x = e.getX(i); y = e.getY(i) }
            }
            true
        }
        fun label(size: Float) = TextView(this).apply { textSize = size; setTextColor(Color.WHITE); setShadowLayer(4 * d, 0f, 0f, Color.BLACK) }
        numbers = label(14f).apply { setPadding(dp(14), dp(10), dp(14), dp(10)); setText(R.string.starting); importantForAccessibility = View.IMPORTANT_FOR_ACCESSIBILITY_NO }
        title = label(14f).apply { maxLines = 1; setPadding(dp(4), 0, dp(4), dp(8)) }
        fun button(text: Int, press: () -> Unit) = Button(this).apply {
            setText(text); isAllCaps = false; textSize = 14f; setTextColor(Color.WHITE); minWidth = 0; minimumWidth = 0; minHeight = dp(48); setPadding(dp(8), 0, dp(8), 0); stateListAnimator = null
            background = RippleDrawable(ColorStateList.valueOf(0x66FF9A2E), GradientDrawable().apply { cornerRadius = 12 * d; setColor(0xB3140A1E.toInt()); setStroke(dp(1), 0x99C9CDD6.toInt()) }, null)
            setOnClickListener { press() }
        }
        play = button(R.string.play) { if (v[0].toInt() == 2) stop() else go { if (started) Native.resume() else beat() } }
        speed = button(R.string.sixty) { full = !full; pace(); speed.setText(if (full) R.string.full else R.string.sixty) }
        fun row(vararg all: Button) = LinearLayout(this).apply { all.forEach { addView(it, LinearLayout.LayoutParams(0, LinearLayout.LayoutParams.WRAP_CONTENT, 1f).apply { setMargins(dp(4), dp(4), dp(4), dp(4)) }) } }
        val below = LinearLayout(this).apply {
            orientation = LinearLayout.VERTICAL; setPadding(dp(10), 0, dp(10), dp(8)); addView(title)
            addView(row(play, button(R.string.beat) { go { beat() } }, button(R.string.pick) { pick() }))
            addView(row(speed, button(R.string.licenses) { licenses() }))
        }
        val all = FrameLayout(this).apply {
            addView(picture); addView(numbers, FrameLayout.LayoutParams(-2, -2, Gravity.TOP or Gravity.START)); addView(below, FrameLayout.LayoutParams(minOf(dp(460), resources.displayMetrics.let { minOf(it.widthPixels, it.heightPixels) }), -2, Gravity.BOTTOM or Gravity.CENTER_HORIZONTAL))
            setOnApplyWindowInsetsListener { _, i ->
                @Suppress("DEPRECATION") var top = i.stableInsetTop; @Suppress("DEPRECATION") var bottom = i.stableInsetBottom; var left = 0
                if (Build.VERSION.SDK_INT >= 28) i.displayCutout?.let { top = maxOf(top, it.safeInsetTop); bottom = maxOf(bottom, it.safeInsetBottom); left = it.safeInsetLeft }
                numbers.translationY = top.toFloat(); numbers.translationX = left.toFloat(); below.translationY = -bottom.toFloat(); i
            }
        }
        setContentView(all)
        if (Build.VERSION.SDK_INT >= 29) getSystemService(PowerManager::class.java).addThermalStatusListener(mainExecutor) { heat = it; pace() }
        val f = IntentFilter(AudioManager.ACTION_AUDIO_BECOMING_NOISY)
        if (Build.VERSION.SDK_INT >= 33) registerReceiver(unplugged, f, Context.RECEIVER_NOT_EXPORTED) else @SuppressLint("UnspecifiedRegisterReceiverFlag") registerReceiver(unplugged, f)
    }

    private var heat = 0
    private fun pace() = Native.speed(full, heat >= 3) // 3 = the phone itself says it is too hot
    private fun beat() { started = true; title.setText(R.string.beat); Native.beat() }
    private fun go(play: () -> Unit) { if (audio.requestAudioFocus(focus) == AudioManager.AUDIOFOCUS_REQUEST_GRANTED) { wants = true; play() } }
    private fun stop() { wants = false; Native.pause(); audio.abandonAudioFocusRequest(focus) }

    private fun pick() {
        try { startActivityForResult(Intent(Intent.ACTION_OPEN_DOCUMENT).addCategory(Intent.CATEGORY_OPENABLE).setType("audio/*"), 1) }
        catch (_: ActivityNotFoundException) { Toast.makeText(this, R.string.no_picker, Toast.LENGTH_LONG).show() }
    }
    override fun onActivityResult(request: Int, result: Int, data: Intent?) {
        super.onActivityResult(request, result, data)
        val u: Uri = data?.data?.takeIf { request == 1 && result == RESULT_OK } ?: return
        val name = runCatching { contentResolver.query(u, arrayOf(OpenableColumns.DISPLAY_NAME), null, null, null)?.use { if (it.moveToFirst()) it.getString(0) else null } }.getOrNull() ?: "song"
        val fd = runCatching { contentResolver.openFileDescriptor(u, "r")?.detachFd() }.getOrNull()
        if (fd == null) Toast.makeText(this, R.string.no_open, Toast.LENGTH_LONG).show()
        else go { started = true; title.text = name.substringBeforeLast('.'); Native.song(fd, name) }
    }
    private fun licenses() {
        val text = assets.list("licenses").orEmpty().sorted().joinToString("\n\n\n") { f -> assets.open("licenses/$f").bufferedReader().use { it.readText() } }
        AlertDialog.Builder(this).setTitle(R.string.licenses).setMessage(text).setPositiveButton(android.R.string.ok, null).show()
    }

    private fun show() {
        Native.numbers(v); val on = v[0].toInt() == 2; getString(if (on) R.string.pause else R.string.play).let { if (play.text != it) play.text = it }
        val wrong = Native.error()
        val now = when {
            wrong.isNotEmpty() -> wrong
            v[9] > 0 && v[11] > 0 -> getString(R.string.resting)
            v[11] == 0f -> getString(R.string.starting)
            else -> getString(R.string.measured, v[2], v[3], if (v[4] > 0) getString(R.string.chip, v[4]) else getString(R.string.no_chip), (v[6] * v[5]).toInt(), (v[7] * v[5]).toInt(), v[1].toInt(),
                when (v[10].toInt()) { 1 -> getString(R.string.lighter); 2 -> getString(R.string.lighter_slow); 3 -> getString(R.string.lighter_heat); else -> "" })
        }
        if (numbers.text.toString() != now) numbers.text = now
    }
    override fun onWindowFocusChanged(has: Boolean) {
        super.onWindowFocusChanged(has); if (!has) return
        if (Build.VERSION.SDK_INT >= 30) { window.setDecorFitsSystemWindows(false); window.insetsController?.let { it.systemBarsBehavior = WindowInsetsController.BEHAVIOR_SHOW_TRANSIENT_BARS_BY_SWIPE; it.hide(WindowInsets.Type.systemBars()) } }
        else @Suppress("DEPRECATION") { window.decorView.systemUiVisibility = View.SYSTEM_UI_FLAG_IMMERSIVE_STICKY or View.SYSTEM_UI_FLAG_FULLSCREEN or View.SYSTEM_UI_FLAG_HIDE_NAVIGATION or View.SYSTEM_UI_FLAG_LAYOUT_FULLSCREEN or View.SYSTEM_UI_FLAG_LAYOUT_HIDE_NAVIGATION or View.SYSTEM_UI_FLAG_LAYOUT_STABLE }
    }
    override fun onStart() { super.onStart(); hand.post(tick) }
    override fun onStop() { super.onStop(); hand.removeCallbacks(tick); if (wants) stop() } // this test has no notification, so it does not play on unseen
    override fun onDestroy() { unregisterReceiver(unplugged); super.onDestroy() }

    override fun surfaceCreated(h: SurfaceHolder) = Native.surface(h.surface)
    override fun surfaceChanged(h: SurfaceHolder, format: Int, w: Int, height: Int) = Unit
    override fun surfaceDestroyed(h: SurfaceHolder) = Native.surface(null)
}
