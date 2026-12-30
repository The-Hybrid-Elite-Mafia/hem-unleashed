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
    /** The visuals, from the first time they are turned on. */
    var stage by mutableStateOf<Stage?>(null)
    var hasPhoto by mutableStateOf(false); private set
    var helperSays by mutableStateOf("")

    private val mayNotify = registerForActivityResult(ActivityResultContracts.RequestPermission()) { }
    private val mayDraw = registerForActivityResult(ActivityResultContracts.RequestPermission()) { ok ->
        heard(ok)
        if (!ok) say("Without that permission the bars stay off. The equalizer works either way.")
    }
    private var askedAt = 0L
    private val mayHear = registerForActivityResult(ActivityResultContracts.RequestPermission()) { ok ->
        heard(ok)
        // After two times no, Android does not ask any more: only its own settings page can change it.
        if (!ok && System.currentTimeMillis() - askedAt < 400) {
            say("Turn it on here: Permissions, Microphone.")
            startActivity(Intent(android.provider.Settings.ACTION_APPLICATION_DETAILS_SETTINGS, Uri.fromParts("package", packageName, null)))
        }
    }
    private val photo = registerForActivityResult(ActivityResultContracts.PickVisualMedia()) { from ->
        if (from != null) Thread {
            val ok = Stage.keepPhoto(this, from)
            runOnUiThread { if (ok) { hasPhoto = true; stage?.photoChanged(); say("Your picture is in.") } else say("That picture could not be read.") }
        }.start()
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
        hasPhoto = Stage.photoFile(this).exists()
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
            val showing = screens.visuals && (screens.full || screens.tab == com.hybridelitemafia.unleashed.equalizer.ui.Tab.Eq && screens.page == com.hybridelitemafia.unleashed.equalizer.ui.EqPage.Eq && screens.sub == null)
            val awake = s.awake || showing && s.visualsAwake
            LaunchedEffect(awake) { if (awake) window.addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON) else window.clearFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON) }
            LaunchedEffect(s.hideBar, screens.full) {
                WindowCompat.getInsetsController(window, window.decorView).run {
                    systemBarsBehavior = WindowInsetsControllerCompat.BEHAVIOR_SHOW_TRANSIENT_BARS_BY_SWIPE
                    if (screens.full) return@run hide(WindowInsetsCompat.Type.systemBars())
                    show(WindowInsetsCompat.Type.navigationBars())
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

    override fun onStart() { super.onStart(); heard(checkSelfPermission(Manifest.permission.RECORD_AUDIO) == PackageManager.PERMISSION_GRANTED); EqService.run(this); bars.showing = true }
    override fun onStop() { bars.showing = false; Store.flush(); super.onStop() }
    override fun onDestroy() { helper.close(); bars.close(); stage?.close(); super.onDestroy() }

    fun say(t: String) = Toast.makeText(this, t, Toast.LENGTH_LONG).show()
    private fun heard(ok: Boolean) { bars.allowed = ok; stage?.mayHear = ok }
    fun askToHear() { askedAt = System.currentTimeMillis(); mayHear.launch(Manifest.permission.RECORD_AUDIO) }
    fun pickPhoto() = launch { photo.launch(androidx.activity.result.PickVisualMediaRequest(ActivityResultContracts.PickVisualMedia.ImageOnly)) }
    fun dropPhoto() { Stage.photoFile(this).delete(); hasPhoto = false; stage?.photoChanged() }
    fun askToDraw() = mayDraw.launch(Manifest.permission.RECORD_AUDIO)
    fun writeFile(name: String, bytes: ByteArray) { ready = bytes; launch { writer.launch(name) } }
    fun readFile(done: (String, ByteArray) -> Unit) { taker = done; launch { reader.launch(arrayOf("*/*")) } }
    private fun launch(f: () -> Unit) = try { f() } catch (_: android.content.ActivityNotFoundException) { say("This phone has no file picker.") }
    fun open(link: String) = try { startActivity(Intent(Intent.ACTION_VIEW, Uri.parse(link))) } catch (_: android.content.ActivityNotFoundException) { say("Nothing on this phone can open that.") }
    private fun nameOf(u: Uri) = contentResolver.query(u, arrayOf(OpenableColumns.DISPLAY_NAME), null, null, null)?.use { if (it.moveToFirst()) it.getString(0) else null } ?: "Preset"
}
