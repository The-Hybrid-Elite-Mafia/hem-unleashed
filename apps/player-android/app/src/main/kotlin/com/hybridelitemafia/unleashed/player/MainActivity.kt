// HEM Unleashed. Copyright (C) 2026 Hybrid Elite Mafia. GPL-3.0-or-later.
package com.hybridelitemafia.unleashed.player

import android.Manifest
import android.content.Intent
import android.content.pm.PackageManager
import android.content.ContentUris
import android.net.Uri
import android.provider.DocumentsContract
import android.provider.MediaStore
import kotlinx.coroutines.CompletableDeferred
import android.os.*
import androidx.activity.*
import androidx.activity.compose.setContent
import androidx.activity.result.contract.ActivityResultContracts

class MainActivity : ComponentActivity() {
    private val folder = registerForActivityResult(ActivityResultContracts.OpenDocumentTree()) { uri -> if (uri != null) addFolder(uri) }
    private val permission = registerForActivityResult(ActivityResultContracts.RequestPermission()) { ok -> if (ok) wholePhone() else Core.message = "Without that permission, add a folder yourself" }
    private val notices = registerForActivityResult(ActivityResultContracts.RequestPermission()) {}
    private val saveList = registerForActivityResult(ActivityResultContracts.CreateDocument("audio/x-mpegurl")) { uri -> uri?.let { put(it, listText) } }
    private val openList = registerForActivityResult(ActivityResultContracts.OpenMultipleDocuments()) { all -> all.forEach(::importList) }
    private val saveText = registerForActivityResult(ActivityResultContracts.CreateDocument("text/plain")) { uri -> uri?.let { put(it, listText) } }
    private val openPreset = registerForActivityResult(ActivityResultContracts.OpenDocument()) { uri -> uri?.let { readFile(it, ::importPresets) } }
    private var answer: CompletableDeferred<Boolean>? = null
    private val question = registerForActivityResult(ActivityResultContracts.StartIntentSenderForResult()) { answer?.complete(it.resultCode == RESULT_OK) }
    private val writing = registerForActivityResult(ActivityResultContracts.RequestPermission()) { answer?.complete(it) }
    private var pictureDone: ((ByteArray) -> Unit)? = null
    private val openPicture = registerForActivityResult(ActivityResultContracts.GetContent()) { uri -> uri?.let { readFile(it) { _, b -> pictureDone?.invoke(b) } } }
    private var listText = ByteArray(0)

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        Trouble.watch(this)
        enableEdgeToEdge()
        com.hybridelitemafia.unleashed.player.ui.Armor.begin(resources)
        Core.start(this)
        setContent { App(this) }
        if (savedInstanceState == null) { heard(intent); if (intent?.action == Intent.ACTION_MAIN) Core.opened() }
        if (Build.VERSION.SDK_INT >= 33 && savedInstanceState == null && checkSelfPermission(Manifest.permission.POST_NOTIFICATIONS) != PackageManager.PERMISSION_GRANTED)
            notices.launch(Manifest.permission.POST_NOTIFICATIONS)
    }
    override fun onNewIntent(intent: Intent) { super.onNewIntent(intent); heard(intent) }
    private fun heard(i: Intent?) {
        if (i?.action == PLAY_LIST) Core.whenReady { Core.playText(i.getStringExtra("list") ?: return@whenReady, 0) }
        if (i?.action == Intent.ACTION_VIEW && i.flags and Intent.FLAG_ACTIVITY_LAUNCHED_FROM_HISTORY == 0) i.data?.let { openFrom(it, i.type) }
        if (i?.action == MediaStore.INTENT_ACTION_MEDIA_PLAY_FROM_SEARCH) Core.playWords(i.getStringExtra(android.app.SearchManager.QUERY) ?: "")
    }
    /** A file handed over by another app. It plays whatever its length, and does not enter the lists. */
    private fun openFrom(uri: Uri, type: String?) = Core.whenReady {
        val name = Core.io { nameOf(uri) }
        if (name.substringAfterLast('.', "").lowercase() in listOf("m3u", "m3u8", "pls") || type?.contains("mpegurl") == true) { importList(uri); return@whenReady }
        try { Core.openFile(Core.io { reach(uri, name) }, name) } catch (e: java.io.IOException) { Core.message = "Could not open $name: ${e.message}" } catch (_: SecurityException) { Core.message = "The other app did not let us open $name" }
    }
    private fun nameOf(uri: Uri): String = (try { if (uri.scheme == "content") contentResolver.query(uri, arrayOf(android.provider.OpenableColumns.DISPLAY_NAME), null, null, null)?.use { if (it.moveToFirst()) it.getString(0) else null } else null } catch (_: RuntimeException) { null })
        ?: uri.lastPathSegment?.substringAfterLast('/') ?: "Song"
    /** The file's plain path when we may read it, so the library knows it again. Else the address we were given, or a copy when that can only be read once through. */
    private fun reach(uri: Uri, name: String): String {
        if (uri.scheme == "file") return uri.path ?: throw java.io.IOException("no such file")
        val media = if (uri.authority == MediaStore.AUTHORITY) uri else if (uri.authority == "com.android.providers.media.documents") DocumentsContract.getDocumentId(uri).substringAfter("audio:", "").toLongOrNull()?.let { ContentUris.withAppendedId(MediaStore.Audio.Media.EXTERNAL_CONTENT_URI, it) } else null
        val path = try { media?.let { m -> @Suppress("DEPRECATION") contentResolver.query(m, arrayOf(MediaStore.Audio.Media.DATA), null, null, null)?.use { if (it.moveToFirst()) it.getString(0) else null } } } catch (_: RuntimeException) { null }
        if (path != null && java.io.File(path).canRead()) return path
        val ok = contentResolver.openFileDescriptor(uri, "r")?.use { try { android.system.Os.lseek(it.fileDescriptor, 0, android.system.OsConstants.SEEK_CUR); true } catch (_: android.system.ErrnoException) { false } } ?: throw java.io.IOException("the other app gave nothing")
        if (ok) return uri.toString()
        val at = java.io.File(cacheDir, "opened").also { it.deleteRecursively(); it.mkdirs() }
        val copy = java.io.File(at, name.replace('/', ' ').takeLast(100))
        (contentResolver.openInputStream(uri) ?: throw java.io.IOException("the other app gave nothing")).use { i -> copy.outputStream().use { i.copyTo(it) } }
        return copy.path
    }
    /** An icon on the home screen that plays one list. The phone asks the listener first. */
    fun shortcut(name: String, list: ListRef) {
        val m = getSystemService(android.content.pm.ShortcutManager::class.java)
        if (m?.isRequestPinShortcutSupported != true) { Core.message = "This home screen does not take shortcuts"; return }
        m.requestPinShortcut(shortcutFor(name, list), null)
    }
    fun shortcutFor(name: String, list: ListRef): android.content.pm.ShortcutInfo = android.content.pm.ShortcutInfo.Builder(this, "list ${list.text()}").setShortLabel(name.ifEmpty { "Playlist" }).setIcon(android.graphics.drawable.Icon.createWithResource(this, R.mipmap.ic_launcher))
        .setIntent(Core.open(this).setAction(PLAY_LIST).putExtra("list", list.text())).build()
    companion object { const val PLAY_LIST = "com.hybridelitemafia.unleashed.player.PLAY_LIST" }

    private val saveTable = registerForActivityResult(ActivityResultContracts.CreateDocument("text/csv")) { uri -> uri?.let(::writeStats) }
    fun saveStats() = saveTable.launch("HEM Unleashed play counts ${java.time.LocalDate.now()}.csv")
    fun writeStats(to: Uri) = Core.go { put(to, Core.io { statsTable(Core.songs(Core.ids(ListRef(Kind.AllSongs)).toList())) }.toByteArray()) }

    fun shareText(t: String) = try { startActivity(Intent.createChooser(Intent(Intent.ACTION_SEND).setType("text/plain").putExtra(Intent.EXTRA_TEXT, t), null)) } catch (_: android.content.ActivityNotFoundException) { Core.message = "This phone has nothing to share with" }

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
        Core.go { val r = Core.io { Core.roots() }; if (all !in r) Core.setRoots(r + all) else Core.scan(false, tell = true) }
    }

    private val saveBackup = registerForActivityResult(ActivityResultContracts.CreateDocument("application/octet-stream")) { uri -> uri?.let(::writeBackup) }
    private val openBackup = registerForActivityResult(ActivityResultContracts.OpenDocument()) { uri -> uri?.let(::readBackup) }
    private var parts = 0
    fun backup(what: Int) { parts = what; saveBackup.launch("HEM Unleashed ${java.time.LocalDate.now()}.hembackup") }
    fun restore(what: Int) { parts = what; openBackup.launch(arrayOf("*/*")) }
    fun writeBackup(to: Uri, what: Int = parts) = Core.go {
        Core.message = Core.writing { Core.afterAll {
            val f = java.io.File(cacheDir, "out.hembackup").also { it.delete() } // the player never writes over a file
            try {
                Native.ask(Do.Backup, Pack().s(f.path).i(what))
                contentResolver.openOutputStream(to, "wt")!!.use { o -> f.inputStream().use { it.copyTo(o) } }
                "Backup saved"
            } catch (e: java.io.IOException) { "Could not save: ${e.message}" } finally { f.delete() }
        } }
    }
    fun readBackup(from: Uri, what: Int = parts) = Core.go {
        val f = java.io.File(cacheDir, "in.hembackup")
        try {
            val got = Core.writing { Core.afterAll { contentResolver.openInputStream(from)!!.use { i -> f.outputStream().use { i.copyTo(it) } }; Native.ask(Do.Restore, Pack().s(f.path).i(what)).i() } }
            Core.reread()
            Core.message = "Your backup is back" + if (got and 64 != 0) ". From another phone? Then add your music folders again" else ""
        } catch (e: java.io.IOException) { Core.message = "Could not read it: ${e.message}" } finally { f.delete() }
    }

    fun pickPicture(done: (ByteArray) -> Unit) { pictureDone = done; openPicture.launch("image/*") }

    /** The phone's own number for a music file, when it knows the file. */
    private fun listed(path: String): Long? = @Suppress("DEPRECATION") contentResolver.query(MediaStore.Audio.Media.EXTERNAL_CONTENT_URI, arrayOf(MediaStore.Audio.Media._ID), MediaStore.Audio.Media.DATA + "=?", arrayOf(path), null)?.use { if (it.moveToFirst()) it.getLong(0) else null }
    /** Has the phone look at these files, and waits until it did, or until it takes too long. */
    private suspend fun lookAt(paths: List<String>) {
        for (part in paths.chunked(200)) {
            val left = java.util.concurrent.atomic.AtomicInteger(part.size); val done = CompletableDeferred<Unit>()
            android.media.MediaScannerConnection.scanFile(applicationContext, part.toTypedArray(), null) { _, _ -> if (left.decrementAndGet() == 0) done.complete(Unit) }
            kotlinx.coroutines.withTimeoutOrNull(60_000) { done.await() }
        }
    }
    /** Where each song's file may be changed (or deleted), after asking the phone. Null when the listener said no. */
    private suspend fun allowed(songs: List<Song>, delete: Boolean): Map<Long, String>? {
        val out = HashMap<Long, String>()
        val ask = ArrayList<Pair<Song, Uri>>(); val unknown = ArrayList<Song>()
        for (s in songs) {
            if (s.stream) continue
            if (s.uri.startsWith("content:")) { out[s.id] = s.uri; continue }
            if (Core.io { java.io.File(s.uri).canWrite() }) { out[s.id] = s.uri; continue }
            if (Build.VERSION.SDK_INT < 30) {
                if (checkSelfPermission(Manifest.permission.WRITE_EXTERNAL_STORAGE) != PackageManager.PERMISSION_GRANTED) {
                    answer = CompletableDeferred(); writing.launch(Manifest.permission.WRITE_EXTERNAL_STORAGE)
                    if (!answer!!.await()) return null
                }
                out[s.id] = s.uri
                continue
            }
            val id = Core.io { listed(s.uri) }
            if (id != null) ask += s to ContentUris.withAppendedId(MediaStore.Audio.Media.EXTERNAL_CONTENT_URI, id) else unknown += s
        }
        // Files the phone has not noticed yet: have it look at them now, then they can be asked for like the rest.
        if (unknown.isNotEmpty()) {
            if (unknown.size > 100) Core.message = "Getting ${Core.songs(unknown.size)} ready"
            lookAt(unknown.map { it.uri })
            for (s in unknown) {
                val id = Core.io { listed(s.uri) }
                if (id != null) ask += s to ContentUris.withAppendedId(MediaStore.Audio.Media.EXTERNAL_CONTENT_URI, id)
                else if (songs.size == 1) throw PlayerProblem("${s.name}: the phone does not list this file, so it can not be changed. Add its folder with Add a folder.")
            }
        }
        if (ask.isNotEmpty() && Build.VERSION.SDK_INT >= 30) {
            // The phone takes only so many files in one question. Many songs mean it asks more than once.
            val parts = ask.chunked(500)
            for ((n, part) in parts.withIndex()) {
            val u = part.map { it.second }
            answer = CompletableDeferred()
            question.launch(androidx.activity.result.IntentSenderRequest.Builder(if (delete) MediaStore.createDeleteRequest(contentResolver, u) else MediaStore.createWriteRequest(contentResolver, u)).build())
            // A no stops it right there. What an earlier yes already did still has to be written down, and nothing more.
            if (!answer!!.await()) { if (n == 0) return null; val done = parts.take(n).flatten().map { it.first.id }.toSet(); return out.filterKeys { it in done } }
            part.forEach { (s, m) -> out[s.id] = if (delete) "" else m.toString() } // deleted by the phone itself
            }
        }
        return out
    }
    /** Field number (as in bridge.cpp) to its new value. */
    fun writeTags(songs: List<Song>, fields: Map<Int, ByteArray>, done: () -> Unit) = Core.go {
        val to = allowed(songs, false) ?: return@go
        var bad = ""
        Core.writing { for (s in songs) {
            val p = Pack().s(to[s.id] ?: continue).s(s.name).i(fields.size)
            fields.forEach { (k, v) -> p.i(k).b(v) }
            try { Core.io { Native.ask(Do.WriteTags, p) } } catch (e: PlayerProblem) { bad = "${s.name}: ${e.message}" }
        } }
        Core.message = bad.ifEmpty { "Saved in ${Core.songs(to.size)}" }
        if (11 in fields) Core.newCovers()
        done()
        Core.scan(false, quiet = true)
    }
    fun deleteFiles(songs: List<Song>) = Core.go {
        val to = allowed(songs, true) ?: return@go
        var n = 0
        Core.writing { for ((i, s) in songs.withIndex()) {
            if (songs.size > 100 && i % 50 == 0) Core.message = "Deleting, $i of ${songs.size}"
            val u = to[s.id] ?: continue
            val gone = Core.io { try { if (u.isEmpty()) true else if (u.startsWith("content:")) DocumentsContract.deleteDocument(contentResolver, Uri.parse(u)) else java.io.File(u).delete() } catch (_: Exception) { false } }
            if (gone) { n++; Core.io { if (s.id < 0) Native.ask(Do.ForgetFile, Pack().s(s.uri)) else Native.ask(Do.Forget, Pack().l(s.id)) } }
        } }
        Core.changed(); if (songs.any { it.id < 0 }) Core.leftChanged()
        Core.message = if (n == songs.size) "${Core.songs(n)} deleted" else "$n of ${songs.size} deleted. The phone would not let go of the rest. Add their folder with Add a folder, then try again."
    }
    fun webSearch(words: String) = try { startActivity(Intent(Intent.ACTION_WEB_SEARCH).putExtra(android.app.SearchManager.QUERY, words)) } catch (_: android.content.ActivityNotFoundException) { Core.message = "This phone has no search app" }

    fun exportList(name: String, id: Long) = Core.go {
        listText = Core.io { Native.ask(Do.Export, Pack().l(id)).raw() }
        saveList.launch("$name.m3u8")
    }
    private val saveAll = registerForActivityResult(ActivityResultContracts.OpenDocumentTree()) { uri -> uri?.let(::exportInto) }
    fun exportAll() = try { saveAll.launch(null) } catch (_: android.content.ActivityNotFoundException) { Core.message = "This phone has no folder chooser" }
    private fun exportInto(tree: Uri) = Core.go {
        Core.message = Core.io {
            val at = DocumentsContract.buildDocumentUriUsingTree(tree, DocumentsContract.getTreeDocumentId(tree))
            var n = 0
            try {
                for (g in Core.groups(Kind.Playlist)) {
                    val f = DocumentsContract.createDocument(contentResolver, at, "audio/x-mpegurl", "${g.title.replace('/', ' ')}.m3u8") ?: continue
                    contentResolver.openOutputStream(f, "wt")!!.use { it.write(Native.ask(Do.Export, Pack().l(g.key.toLong())).raw()) }
                    n++
                }
                if (n == 1) "1 playlist saved" else "$n playlists saved"
            } catch (e: Exception) { "Stopped after $n: ${e.message}" }
        }
    }
    private fun put(uri: Uri, b: ByteArray) = Core.go {
        Core.message = Core.writing { Core.io { try { contentResolver.openOutputStream(uri, "wt")!!.use { it.write(b) }; "Saved" } catch (e: java.io.IOException) { "Could not save: ${e.message}" } } }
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
