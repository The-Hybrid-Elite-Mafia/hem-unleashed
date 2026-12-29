// HEM Unleashed. GPL-3.0-or-later.
package com.hybridelitemafia.unleashed.soundtest

import android.Manifest
import android.annotation.SuppressLint
import android.app.Activity
import android.app.AlertDialog
import android.content.Context
import android.content.ActivityNotFoundException
import android.content.Intent
import android.net.Uri
import android.content.pm.PackageManager
import android.graphics.Bitmap
import android.graphics.Canvas
import android.graphics.Paint
import android.graphics.Typeface
import android.graphics.drawable.GradientDrawable
import android.media.AudioManager
import android.media.projection.MediaProjectionConfig
import android.media.projection.MediaProjectionManager
import android.os.Build
import android.os.Bundle
import android.os.Handler
import android.os.Looper
import android.os.SystemClock
import android.view.Gravity
import android.view.View
import android.view.WindowInsets
import android.widget.Button
import android.widget.LinearLayout
import android.widget.ScrollView
import android.widget.Switch
import android.widget.TextView
import java.io.FileDescriptor
import java.io.PrintWriter
import java.util.Locale

class MainActivity : Activity() {
    private class App(val label: String, val pkg: String, val uid: Int)

    private var apps: List<App> = emptyList()
    private var picked: App? = null
    private lateinit var pick: Button
    private lateinit var start: Button
    private lateinit var status: TextView
    private lateinit var delay: TextView
    private lateinit var details: TextView
    private lateinit var limit: TextView
    private lateinit var preset: Button
    private lateinit var way: Button
    private lateinit var permit: Button
    private lateinit var method: Button
    private lateinit var room: Button
    private val rooms = arrayOf("Full drop (cleanest)", "Half drop", "No drop (loudest)")
    private val methods = arrayOf("Direct (no copy)", "Copy (our engine)")
    private lateinit var helper: Helper
    private lateinit var inBar: Bar
    private lateinit var outBar: Bar
    private var ears = "not answered"
    private val main = Handler(Looper.getMainLooper())
    private val presets by lazy { Native.presetNames() }
    private val ways = arrayOf("Automatic", "By sound session", "By main output", "By volume swap (speaker only)")

    override fun onCreate(state: Bundle?) {
        super.onCreate(state)
        if (!Live.running) Muter(this).release()  // puts the volumes back if the phone stopped us halfway
        helper = Helper(this) { r ->
            say(when (r) {
                Helper.Result.GIVEN -> "Done. This phone now lets us find the picked app's own sound and mute only that. If it still plays doubled, restart the phone once."
                Helper.Result.REFUSED -> "You said no, so nothing changed."
                Helper.Result.FAILED -> "It did not work, and nothing changed. Check that Shizuku says it is running, then try again."
            })
        }
        setContentView(build())
        findApps()
        intent.getStringExtra("method")?.let { Live.wantDirect = it == "direct" }
        intent.getIntExtra("preset", -1).let { if (it >= 0) Live.preset = it }
        intent.getIntExtra("drop", -1).let { if (it >= 0) Live.drop = it }
        intent.getStringExtra("way")?.let { w -> Live.way = MuteWay.valueOf(w) }  // used by the automatic test
        intent.getStringExtra("app")?.let { wanted -> apps.firstOrNull { it.pkg == wanted }?.let(::choose) }
    }

    // ---- Look ----
    private fun dp(v: Int) = (v * resources.displayMetrics.density).toInt()
    private fun box(fill: Int, line: Int) = GradientDrawable().apply {
        setColor(fill); setStroke(dp(1), line); cornerRadius = dp(12).toFloat()
    }
    private fun text(size: Float, color: Int = WHITE, bold: Boolean = false) = TextView(this).apply {
        textSize = size; setTextColor(color); if (bold) typeface = Typeface.DEFAULT_BOLD
        setPadding(0, dp(4), 0, dp(4))
    }
    private fun button(label: String, go: () -> Unit) = Button(this).apply {
        text = label; isAllCaps = false; textSize = 16f; setTextColor(WHITE); background = box(PANEL, LINE); stateListAnimator = null
        setOnClickListener { go() }
    }
    private fun LinearLayout.put(v: View, top: Int = 12, height: Int = LinearLayout.LayoutParams.WRAP_CONTENT) =
        addView(v, LinearLayout.LayoutParams(LinearLayout.LayoutParams.MATCH_PARENT, height).apply { topMargin = dp(top) })

    private fun build(): View {
        val page = LinearLayout(this).apply { orientation = LinearLayout.VERTICAL; setPadding(dp(20), dp(16), dp(20), dp(24)) }
        page.put(text(22f, bold = true).apply { text = "HEM SOUND TEST" }, 0)
        page.put(text(15f, GREY).apply { text = "Play a song in the app you pick, then come back here and press Start." }, 0)
        pick = button("Pick an app") { askApp() }
        page.put(pick, height = dp(52))
        method = button("") {
            if (Live.running) stopTest()
            choice("Which way", methods, if (Live.wantDirect) 0 else 1) { Live.wantDirect = it == 0 }
        }
        page.put(method, height = dp(52))
        start = button("Start") { if (Live.running) stopTest() else begin() }.apply { id = R.id.start }
        page.put(start, height = dp(56))
        status = text(18f, bold = true)
        page.put(status, 16)
        delay = text(18f, ORANGE, true)
        page.put(delay, 0)
        inBar = Bar(this, "In"); outBar = Bar(this, "Out")
        page.put(inBar, height = dp(26)); page.put(outBar, 6, dp(26))
        limit = text(15f, GREY, true).apply { text = "Limit"; gravity = Gravity.CENTER; background = box(PANEL, LINE); setPadding(0, dp(10), 0, dp(10)) }
        page.put(limit)
        page.put(Switch(this).apply {
            text = "Our EQ"; textSize = 17f; setTextColor(WHITE); isChecked = Live.eqOn
            setOnCheckedChangeListener { _, on -> Live.eqOn = on }
        }, height = dp(52))
        preset = button("") { choice("Sound", presets, Live.preset) { Live.preset = it } }
        page.put(preset, height = dp(52))
        room = button("") { choice("When a sound boosts, how far the rest drops", rooms, Live.drop) { Live.drop = it } }
        page.put(room, height = dp(52))
        way = button("") { choice("How to mute the original", ways, Live.way.ordinal) { Live.way = MuteWay.entries[it] } }
        page.put(way, height = dp(52))
        permit = button("") { askPermit() }
        page.put(permit, height = dp(52))
        page.put(text(17f, bold = true).apply { text = "What do you hear?" }, 20)
        page.put(LinearLayout(this).apply {
            val each = { LinearLayout.LayoutParams(0, dp(52), 1f).apply { marginEnd = dp(8) } }
            addView(button("Once") { ears = "yes, once"; refresh() }, each())
            addView(button("Doubled") { ears = "no, doubled"; refresh() }, each())
            addView(button("Silent") { ears = "no, silent"; refresh() }, each())
        })
        details = text(13f, GREY)
        page.put(details)
        page.put(button("Send the results") { share() }.apply { setTextColor(ORANGE) }, height = dp(52))
        return ScrollView(this).apply {
            addView(page)
            setOnApplyWindowInsetsListener { v, i ->
                if (Build.VERSION.SDK_INT >= 30) {
                    val b = i.getInsets(WindowInsets.Type.systemBars() or WindowInsets.Type.displayCutout())
                    v.setPadding(b.left, b.top, b.right, b.bottom)
                }
                i
            }
        }
    }

    private fun choice(title: String, names: Array<String>, now: Int, done: (Int) -> Unit) {
        AlertDialog.Builder(this).setTitle(title).setSingleChoiceItems(names, now) { d, i -> done(i); d.dismiss(); refresh() }.show()
    }

    private fun say(words: String) { AlertDialog.Builder(this).setMessage(words).setPositiveButton("OK", null).show() }

    /** One step at a time: get the helper app, start it, then ask. */
    private fun askPermit() {
        val d = AlertDialog.Builder(this).setTitle("One-time permission").setNegativeButton("Close", null)
        when {
            Helper.given(this) -> return say("Already given. Nothing more to do.")
            Helper.running() -> return helper.ask()
            Helper.installed(this) -> d.setMessage("Shizuku is installed but not running. Open it, follow its steps for \"Start via Wireless debugging\", then come back and press this button again.")
                .setPositiveButton("Open Shizuku") { _, _ -> packageManager.getLaunchIntentForPackage(Helper.APP)?.let(::startActivity) }
            else -> d.setMessage("This lets us mute only the app you pick. It needs a free app called Shizuku, just this once. Install it, then come back and press this button again.")
                .setPositiveButton("Get Shizuku") { _, _ ->
                    try {
                        startActivity(Intent(Intent.ACTION_VIEW, Uri.parse("market://details?id=${Helper.APP}")))
                    } catch (_: ActivityNotFoundException) {
                        say("No app store on this phone.")
                    }
                }
        }
        d.show()
    }
    override fun onDestroy() { helper.close(); super.onDestroy() }

    // ---- Picking and starting ----
    private fun findApps() {
        val launch = Intent(Intent.ACTION_MAIN).addCategory(Intent.CATEGORY_LAUNCHER)
        apps = packageManager.queryIntentActivities(launch, 0).map { it.activityInfo.applicationInfo }
            .filter { it.packageName != packageName }.distinctBy { it.packageName }
            .map { App(it.loadLabel(packageManager).toString(), it.packageName, it.uid) }.sortedBy { it.label.lowercase() }
        apps.firstOrNull { it.label.equals("Suno", true) }?.let(::choose)
    }
    private fun choose(a: App) { picked = a; pick.text = "App: ${a.label}" }
    private fun askApp() {
        AlertDialog.Builder(this).setTitle("Which app is playing?")
            .setItems(apps.map { it.label }.toTypedArray()) { _, i -> choose(apps[i]) }.show()
    }

    private fun begin() {
        if (picked == null) return askApp()
        val need = buildList {
            add(Manifest.permission.RECORD_AUDIO)
            if (Build.VERSION.SDK_INT >= 33) add(Manifest.permission.POST_NOTIFICATIONS)
        }.filter { checkSelfPermission(it) != PackageManager.PERMISSION_GRANTED }
        if (need.isNotEmpty() && !asked) {
            asked = true
            return requestPermissions(need.toTypedArray(), 1)
        }
        if (checkSelfPermission(Manifest.permission.RECORD_AUDIO) != PackageManager.PERMISSION_GRANTED) {
            asked = false
            Live.problem = "The phone needs your OK to record sound. Press Start and allow it."
            return
        }
        if (Live.wantDirect) {
            val a = picked ?: return
            startForegroundService(Intent(this, DirectService::class.java).putExtra("uid", a.uid).putExtra("package", a.pkg).putExtra("label", a.label))
            return
        }
        val m = getSystemService(MediaProjectionManager::class.java)
        val ask = if (Build.VERSION.SDK_INT >= 34) m.createScreenCaptureIntent(MediaProjectionConfig.createConfigForDefaultDisplay())
        else m.createScreenCaptureIntent()
        @Suppress("DEPRECATION") startActivityForResult(ask, 2)
    }
    private var asked = false
    override fun onRequestPermissionsResult(code: Int, names: Array<String>, results: IntArray) {
        super.onRequestPermissionsResult(code, names, results)
        begin()
    }

    @Deprecated("Deprecated in Java")
    override fun onActivityResult(code: Int, result: Int, data: Intent?) {
        if (code != 2) return
        val a = picked ?: return
        if (result != RESULT_OK || data == null) {
            Live.problem = "Capture was not allowed. Press Start and choose Start now."
            return
        }
        startForegroundService(Intent(this, SoundService::class.java).putExtra("consent", data)
            .putExtra("uid", a.uid).putExtra("package", a.pkg).putExtra("label", a.label))
    }
    private fun stopTest() {
        stopService(Intent(this, SoundService::class.java))
        stopService(Intent(this, DirectService::class.java))
    }

    // ---- Live readings ----
    private val tick = object : Runnable {
        override fun run() { refresh(); main.postDelayed(this, 100) }
    }
    override fun onResume() { super.onResume(); main.post(tick) }
    override fun onPause() { main.removeCallbacks(tick); super.onPause() }

    private fun soundNow() = Live.lastSoundAt > 0 && SystemClock.uptimeMillis() - Live.lastSoundAt < 1500

    private fun verdict(): Pair<String, Int> = when {
        Live.problem.isNotEmpty() -> Live.problem to RED
        !Live.running -> "Not running" to GREY
        Live.direct && Live.directOn.isEmpty() -> "Starting..." to GREY
        Live.direct -> "Our curve is on ${Live.directOn}." to GREEN
        soundNow() && Live.mutedBy.isEmpty() -> "Getting sound from ${Live.target}, but the original is not muted. You will hear it twice." to ORANGE
        soundNow() -> "Getting sound from ${Live.target}, playing it through our EQ." to GREEN
        Live.heardAnySound -> "${Live.target} went quiet." to GREY
        Live.othersPlaying -> "Something is playing, but no sound comes through. ${Live.target} may block capture." to RED
        else -> "Waiting for ${Live.target} to play." to GREY
    }

    @SuppressLint("SetTextI18n")
    private fun refresh() {
        val (words, color) = verdict()
        status.show(words)
        status.setTextColor(color)
        val delayText = if (Live.wantDirect) "No copy is made, so nothing to hear twice" else if (Live.running && !Live.delayMs.isNaN()) String.format(Locale.US, "Delay: %.0f ms", Live.delayMs) else "Delay: not measured"
        delay.show(delayText)
        start.show(if (Live.running) "Stop" else "Start")
        preset.show("Sound: ${presets[Live.preset]}")
        permit.show(if (Helper.given(this)) "One-time permission: given" else "Give one-time permission")
        method.show("Way: ${methods[if (Live.wantDirect) 0 else 1]}")
        room.show("Rest of the music: ${rooms[Live.drop]}")
        room.visibility = if (Live.wantDirect) View.VISIBLE else View.GONE
        way.visibility = if (Live.wantDirect) View.GONE else View.VISIBLE
        val bars = if (Live.wantDirect) View.GONE else View.VISIBLE
        inBar.visibility = bars; outBar.visibility = bars; limit.visibility = bars
        way.show("Mute: ${ways[Live.way.ordinal]}")
        volumeControlStream = if (Live.mutedBy == "volume swap") AudioManager.STREAM_ALARM else AudioManager.STREAM_MUSIC
        val m = if (Live.running && !Live.direct) SoundService.meters() else floatArrayOf(-120f, -120f, 0f, 0f)
        inBar.db = if (Live.running) Live.inDb else -120f
        Live.inDb = -120f
        outBar.db = maxOf(m[0], m[1])
        val lit = m[3] > 0
        limit.setTextColor(if (lit) RED else GREY)
        limit.background = box(PANEL, if (lit) RED else LINE)
        details.show(report())
    }

    private fun TextView.show(s: String) { if (text.toString() != s) text = s }

    private fun volume(stream: Int) = getSystemService(AudioManager::class.java).getStreamVolume(stream)

    private fun report(): String = if (Live.direct) directReport() else copyReport()

    private fun directReport() = "App: ${Live.target}\nWay: direct, on ${(if (Live.running) Live.directOn else Live.directWasOn).ifEmpty { "nothing" }}\n" +
        "Curve taken by the phone: ${if (Live.directOk) "yes" else "no"}, ${Live.directPoints} points\nHeard: $ears\n" +
        "Phone's output level: ${if (Live.directDb.isNaN()) "not given" else String.format(Locale.US, "%.1f dB", Live.directDb)}\n" +
        "Sound sessions found: ${Live.sessions}\nEQ ${if (Live.eqOn) "on" else "off"}, sound ${presets[Live.preset]}, ${rooms[Live.drop]}\n" +
        (if (Live.problem.isEmpty()) "" else "Problem: ${Live.problem}\n") +
        "Volume: media ${volume(AudioManager.STREAM_MUSIC)}\nSpecial permission: ${if (Live.specialPermission) "given" else "not given"}\n" +
        "Phone: ${Build.MANUFACTURER} ${Build.MODEL}, Android ${Build.VERSION.RELEASE}"

    private fun copyReport(): String = String.format(
        Locale.US,
        "App: %s\nSound came through: %s\nOriginal muted by: %s\nHeard once: %s\nDelay now %s, longest %.0f ms, our engine's part %.1f ms\n" +
            "Gaps: %d, jumps: %d\nPlaying on: %s\nSpecial permission: %s\nPhone: %s %s, Android %s\nSound sessions found: %d\nMute choice: %s, EQ %s, sound %s\nVolume: media %d, alarm %d",
        Live.target.ifEmpty { "-" }, if (Live.heardAnySound) "yes" else "no", (if (Live.running) Live.mutedBy else Live.wasMutedBy).ifEmpty { "nothing" }, ears,
        if (Live.delayMs.isNaN()) "not measured" else String.format(Locale.US, "%.0f ms", Live.delayMs), Live.worstDelayMs, Live.engineMs,
        Live.gaps, Live.skips, Live.device.ifEmpty { "-" }, if (Live.specialPermission) "given" else "not given",
        Build.MANUFACTURER, Build.MODEL, Build.VERSION.RELEASE,
        Live.sessions, ways[Live.way.ordinal], if (Live.eqOn) "on" else "off", presets[Live.preset],
        volume(AudioManager.STREAM_MUSIC), volume(AudioManager.STREAM_ALARM),
    )

    private fun share() {
        startActivity(Intent.createChooser(Intent(Intent.ACTION_SEND).setType("text/plain").putExtra(Intent.EXTRA_TEXT, report()), "Send the results"))
    }

    /** Plain-text readings for the automatic test: adb shell dumpsys activity <this screen>. With "picture", also a picture. */
    override fun dump(prefix: String, fd: FileDescriptor?, out: PrintWriter, args: Array<String>?) {
        if (args?.contains("picture") == true) window.decorView.let { v ->
            val b = Bitmap.createBitmap(v.width, v.height, Bitmap.Config.ARGB_8888)
            v.draw(Canvas(b))
            openFileOutput("screen.png", MODE_PRIVATE).use { b.compress(Bitmap.CompressFormat.PNG, 100, it) }
        }
        val at = IntArray(2).also(start::getLocationOnScreen)
        out.println("START-BUTTON ${at[0] + start.width / 2} ${at[1] + start.height / 2}")
        out.println("STATUS ${status.text}\n${delay.text}\nIn level ${inBar.db.toInt()} dB\nOut level ${outBar.db.toInt()} dB\n${report()}")
    }

    /** A level bar from -60 to 0 dB in solid blocks. */
    private class Bar(c: Context, val name: String) : View(c) {
        init { contentDescription = "$name level" }
        var db = -120f
            set(v) { if (field != v) { field = v; invalidate() } }
        private val paint = Paint(Paint.ANTI_ALIAS_FLAG)
        override fun onDraw(c: Canvas) {
            val d = resources.displayMetrics.density
            paint.color = GREY; paint.textSize = 13 * d
            c.drawText(name, 0f, height / 2f + 5 * d, paint)
            val left = 34 * d
            val step = (width - left) / 30
            for (i in 0 until 30) {
                val at = -60f + 2 * i
                paint.color = if (db < at || db < -60) LINE else if (at >= -4) RED else if (at >= -12) YELLOW else GREEN
                c.drawRect(left + i * step, 3 * d, left + (i + 1) * step - 2 * d, height - 3 * d, paint)
            }
        }
    }

    companion object {
        const val WHITE = 0xFFEEF2F6.toInt()
        const val GREY = 0xFFAEB8C4.toInt()
        const val PANEL = 0xFF161A20.toInt()
        const val LINE = 0xFF2A303C.toInt()
        const val ORANGE = 0xFFFF9A2E.toInt()
        const val GREEN = 0xFF3BE07A.toInt()
        const val YELLOW = 0xFFFFD23F.toInt()
        const val RED = 0xFFFF5A4F.toInt()
    }
}
