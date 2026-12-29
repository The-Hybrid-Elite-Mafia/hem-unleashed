// HEM Unleashed. Copyright (C) 2026 Hybrid Elite Mafia. GPL-3.0-or-later.
package com.hybridelitemafia.unleashed.player

import android.Manifest
import android.content.Intent
import android.content.pm.PackageManager
import android.net.Uri
import android.os.*
import androidx.activity.*
import androidx.activity.compose.setContent
import androidx.activity.result.contract.ActivityResultContracts

class MainActivity : ComponentActivity() {
    private val folder = registerForActivityResult(ActivityResultContracts.OpenDocumentTree()) { uri -> if (uri != null) addFolder(uri) }
    private val permission = registerForActivityResult(ActivityResultContracts.RequestPermission()) { ok -> if (ok) wholePhone() else Core.message = "Without that permission, add a folder yourself" }
    private val notices = registerForActivityResult(ActivityResultContracts.RequestPermission()) {}
    private val saveList = registerForActivityResult(ActivityResultContracts.CreateDocument("audio/x-mpegurl")) { uri -> uri?.let { put(it, listText) } }
    private val openList = registerForActivityResult(ActivityResultContracts.OpenDocument()) { uri -> uri?.let(::importList) }
    private val saveText = registerForActivityResult(ActivityResultContracts.CreateDocument("text/plain")) { uri -> uri?.let { put(it, listText) } }
    private val openPreset = registerForActivityResult(ActivityResultContracts.OpenDocument()) { uri -> uri?.let { readFile(it, ::importPresets) } }
    private var listText = ByteArray(0)

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        enableEdgeToEdge()
        Core.start(this)
        setContent { App(this) }
        if (Build.VERSION.SDK_INT >= 33 && savedInstanceState == null && checkSelfPermission(Manifest.permission.POST_NOTIFICATIONS) != PackageManager.PERMISSION_GRANTED)
            notices.launch(Manifest.permission.POST_NOTIFICATIONS)
    }
    override fun onStop() { super.onStop(); if (Core.ready) Core.save() }

    fun pickFolder() = try { folder.launch(null) } catch (_: android.content.ActivityNotFoundException) { Core.message = "This phone has no folder chooser" }
    private fun addFolder(uri: Uri) {
        contentResolver.takePersistableUriPermission(uri, Intent.FLAG_GRANT_READ_URI_PERMISSION or Intent.FLAG_GRANT_WRITE_URI_PERMISSION)
        Core.go { val r = Core.io { Core.roots() }; if (uri.toString() !in r) Core.setRoots(r + uri.toString()) }
    }
    /** Every music file on the phone, without picking folders one by one. */
    fun findAll() {
        val p = if (Build.VERSION.SDK_INT >= 33) Manifest.permission.READ_MEDIA_AUDIO else Manifest.permission.READ_EXTERNAL_STORAGE
        if (checkSelfPermission(p) == PackageManager.PERMISSION_GRANTED) wholePhone() else permission.launch(p)
    }
    private fun wholePhone() {
        @Suppress("DEPRECATION") val all = Environment.getExternalStorageDirectory().path
        Core.go { val r = Core.io { Core.roots() }; if (all !in r) Core.setRoots(r + all) else Core.scan(false) }
    }

    fun exportList(name: String, id: Long) = Core.go {
        listText = Core.io { Native.ask(Do.Export, Pack().l(id)).raw() }
        saveList.launch("$name.m3u8")
    }
    private fun put(uri: Uri, b: ByteArray) = Core.go {
        Core.message = Core.io { try { contentResolver.openOutputStream(uri, "wt")!!.use { it.write(b) }; "Saved" } catch (e: java.io.IOException) { "Could not save: ${e.message}" } }
    }
    fun pickList() = openList.launch(arrayOf("*/*"))
    fun savePresets(name: String) = Core.go {
        listText = Core.io { Native.ask(Do.ExportPresets, Pack().s(name)).raw() }
        saveText.launch("${name.ifEmpty { "My presets" }.replace('/', ' ')}.hempreset")
    }
    fun pickPresets() = openPreset.launch(arrayOf("*/*"))
    private fun importPresets(name: String, text: ByteArray) = Core.go {
        val names = Core.io { Native.ask(Do.ImportPresets, Pack().s(name).b(text)).list { s() } }
        Core.message = if (names.size == 1) "${names[0]} added" else "${names.size} presets added"
    }
    private fun importList(uri: Uri) = readFile(uri) { name, text -> addList(name, text) }
    private fun readFile(uri: Uri, done: (String, ByteArray) -> Unit) = Core.go {
        val (name, text) = Core.io {
            val n = contentResolver.query(uri, arrayOf(android.provider.OpenableColumns.DISPLAY_NAME), null, null, null)?.use { if (it.moveToFirst()) it.getString(0) else null } ?: "Playlist"
            n.substringBeforeLast('.') to try { contentResolver.openInputStream(uri)!!.use { it.readNBytesCompat(4 shl 20) } } catch (_: java.io.IOException) { ByteArray(0) }
        }
        done(name, text)
    }
    private fun addList(name: String, text: ByteArray) = Core.go {
        val u = Core.io { Native.ask(Do.Import, Pack().s(name).b(text)) }
        u.l()
        val found = u.i(); val lost = u.i()
        Core.changed()
        Core.message = "$name: ${Core.songs(found)} found" + if (lost > 0) ", $lost not found" else ""
    }
    private fun java.io.InputStream.readNBytesCompat(most: Int): ByteArray {
        val o = java.io.ByteArrayOutputStream(); val b = ByteArray(65536)
        while (o.size() < most) { val n = read(b); if (n < 0) break; o.write(b, 0, n) }
        return o.toByteArray()
    }
    fun share(songs: List<Song>) = Core.go {
        val uris = Core.io { songs.filter { it.uri.startsWith("content:") }.map { Uri.parse(it.uri) } }
        if (uris.isEmpty()) { Core.message = "Songs can be shared when their folder was added with Add a folder"; return@go }
        val i = Intent(Intent.ACTION_SEND_MULTIPLE).setType("audio/*").putParcelableArrayListExtra(Intent.EXTRA_STREAM, ArrayList(uris)).addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION)
        startActivity(Intent.createChooser(i, null))
    }
}
