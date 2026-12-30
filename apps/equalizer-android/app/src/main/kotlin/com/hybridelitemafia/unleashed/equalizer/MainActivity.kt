// HEM Unleashed. Copyright (C) 2026 Hybrid Elite Mafia. GPL-3.0-or-later.
package com.hybridelitemafia.unleashed.equalizer

import android.Manifest
import android.content.Intent
import android.content.pm.ActivityInfo
import android.content.pm.PackageManager
import android.net.Uri
import android.os.Build
import android.os.Bundle
import android.provider.OpenableColumns
import android.view.WindowManager
import android.widget.Toast
import androidx.activity.*
import androidx.activity.compose.setContent
import androidx.activity.result.contract.ActivityResultContracts
import androidx.compose.runtime.*
import androidx.core.view.WindowCompat
import androidx.core.view.WindowInsetsCompat
import androidx.core.view.WindowInsetsControllerCompat
import com.hybridelitemafia.unleashed.equalizer.ui.App
import com.hybridelitemafia.unleashed.equalizer.ui.Screens
import java.io.IOException

class MainActivity : ComponentActivity() {
    val bars = Bars()
    val screens = Screens(this)
    lateinit var helper: Helper; private set
    var helperSays by mutableStateOf("")

    private val mayNotify = registerForActivityResult(ActivityResultContracts.RequestPermission()) { }
    private val mayDraw = registerForActivityResult(ActivityResultContracts.RequestPermission()) { ok ->
        bars.allowed = ok
        if (!ok) say("Without that permission the bars stay off. The equalizer works either way.")
    }
    private var ready: ByteArray = ByteArray(0)
    private val writer = registerForActivityResult(ActivityResultContracts.CreateDocument("application/octet-stream")) { to ->
        if (to != null) say(try { contentResolver.openOutputStream(to, "wt")!!.use { it.write(ready) }; "Saved." } catch (_: IOException) { "The file could not be written." })
    }
    private var taker: (String, ByteArray) -> Unit = { _, _ -> }
    private val reader = registerForActivityResult(ActivityResultContracts.OpenDocument()) { from ->
        if (from != null) try {
            val bytes = contentResolver.openInputStream(from)!!.use { s -> s.readBytes().also { if (it.size > 8 shl 20) throw IOException("too big") } }
            taker(nameOf(from), bytes)
        } catch (_: IOException) { say("The file could not be opened.") }
    }

    override fun onCreate(b: Bundle?) {
        com.hybridelitemafia.unleashed.equalizer.ui.Armor.begin(resources)
        super.onCreate(b)
        Store.start(this)
        enableEdgeToEdge(SystemBarStyle.dark(0), SystemBarStyle.dark(0))
        bars.allowed = checkSelfPermission(Manifest.permission.RECORD_AUDIO) == PackageManager.PERMISSION_GRANTED
        helper = Helper(this) { r ->
            helperSays = when (r) {
                Helper.Result.GIVEN -> "Done. You can pick apps now."
                Helper.Result.REFUSED -> "The helper app was told no. Tap the button to try again."
                Helper.Result.FAILED -> "That did not work. Open the helper app, press Start there, then try again."
            }
            if (r == Helper.Result.GIVEN) EqService.run(this)
        }
        if (Build.VERSION.SDK_INT >= 33 && checkSelfPermission(Manifest.permission.POST_NOTIFICATIONS) != PackageManager.PERMISSION_GRANTED && b == null) mayNotify.launch(Manifest.permission.POST_NOTIFICATIONS)
        setContent {
            val s = Store.saved
            LaunchedEffect(s.awake) { if (s.awake) window.addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON) else window.clearFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON) }
            LaunchedEffect(s.hideBar) {
                WindowCompat.getInsetsController(window, window.decorView).run {
                    systemBarsBehavior = WindowInsetsControllerCompat.BEHAVIOR_SHOW_TRANSIENT_BARS_BY_SWIPE
                    if (s.hideBar) hide(WindowInsetsCompat.Type.statusBars()) else show(WindowInsetsCompat.Type.statusBars())
                }
            }
            LaunchedEffect(s.turn) {
                requestedOrientation = when (s.turn) {
                    Turn.Follow -> ActivityInfo.SCREEN_ORIENTATION_UNSPECIFIED
                    Turn.Upright -> ActivityInfo.SCREEN_ORIENTATION_SENSOR_PORTRAIT
                    Turn.Sideways -> ActivityInfo.SCREEN_ORIENTATION_SENSOR_LANDSCAPE
                }
            }
            App(this)
        }
    }

    override fun onStart() { super.onStart(); EqService.run(this); bars.showing = true }
    override fun onStop() { bars.showing = false; Store.flush(); super.onStop() }
    override fun onDestroy() { helper.close(); bars.close(); super.onDestroy() }

    fun say(t: String) = Toast.makeText(this, t, Toast.LENGTH_LONG).show()
    fun askToDraw() = mayDraw.launch(Manifest.permission.RECORD_AUDIO)
    fun writeFile(name: String, bytes: ByteArray) { ready = bytes; launch { writer.launch(name) } }
    fun readFile(done: (String, ByteArray) -> Unit) { taker = done; launch { reader.launch(arrayOf("*/*")) } }
    private fun launch(f: () -> Unit) = try { f() } catch (_: android.content.ActivityNotFoundException) { say("This phone has no file picker.") }
    fun open(link: String) = try { startActivity(Intent(Intent.ACTION_VIEW, Uri.parse(link))) } catch (_: android.content.ActivityNotFoundException) { say("Nothing on this phone can open that.") }
    private fun nameOf(u: Uri) = contentResolver.query(u, arrayOf(OpenableColumns.DISPLAY_NAME), null, null, null)?.use { if (it.moveToFirst()) it.getString(0) else null } ?: "Preset"
}
