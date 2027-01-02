// HEM Unleashed. Copyright (C) 2026 Hybrid Elite Mafia. GPL-3.0-or-later.
package com.hybridelitemafia.unleashed.player

import android.annotation.SuppressLint
import android.content.Context
import android.media.*
import android.net.Uri
import android.os.Build
import android.provider.DocumentsContract
import androidx.annotation.Keep
import java.io.ByteArrayOutputStream
import java.io.InputStream
import java.net.HttpURLConnection
import java.net.URI
import java.net.URL
import java.nio.ByteBuffer
import java.nio.ByteOrder

/** The things the shared player can be asked to do. The order matches `enum Do` in bridge.cpp. */
enum class Do {
    Open, Now, PlayList, PlayQueue, Transport, Seek, Skip, Repeat, Shuffle, Sleep, Enqueue, Save,
    Ids, Songs, Groups, Folders, Counts, Like, Stars, ResetStats, Forget, Bookmark, Bookmarks, DropBookmark,
    Roots, SetRoots, Scan, ScanStop, ScanNow, SongByUri,
    NewPlaylist, RenamePlaylist, DropPlaylist, AddTo, Items, MoveItems, RemoveItems, SortItems, NoDoubles, Export, Import, AddStream, EditStream,
    Options, Option, SetOption, Get, Set,
    Knobs, Turn, AddBand, RemoveBand, Presets, LoadPreset, SavePreset, DropPreset, Reverbs, LoadReverb, Curve, Meters,
    Shape, Cover, Lyrics, Duck, Backup, Restore,
    RenamePreset, ExportPresets, ImportPresets, Assign, Assigned, Device,
    PhonesLoad, PhonesFind, PhonesSuggest, PhonesUse, Tags, WriteTags,
    Analyze, AnalyzeStop, AnalyzeNow, Score, DacVolume, DacRest, PlaceOf, AlbumsOf, Spread, PresetCurve, Session, Visuals, OpenFile, LeftOut, ForgetFile,
}

class PlayerProblem(message: String) : Exception(message)

/** A message to the player. */
class Pack {
    private val out = ByteArrayOutputStream()
    private fun put(size: Int, f: (ByteBuffer) -> Unit) = apply { out.write(ByteBuffer.allocate(size).order(ByteOrder.LITTLE_ENDIAN).also(f).array()) }
    fun i(v: Int) = put(4) { it.putInt(v) }
    fun i(v: Boolean) = i(if (v) 1 else 0)
    fun l(v: Long) = put(8) { it.putLong(v) }
    fun d(v: Double) = put(8) { it.putDouble(v) }
    fun s(v: String) = b(v.toByteArray())
    fun b(v: ByteArray) = i(v.size).also { out.write(v) }
    fun ls(v: Collection<Long>) = i(v.size).also { v.forEach(::l) }
    fun list(v: Collection<Int>) = i(v.size).also { v.forEach(::i) }
    fun bytes(): ByteArray = out.toByteArray()
}

/** An answer from the player. */
class Unpack(b: ByteArray) {
    private val b = ByteBuffer.wrap(b).order(ByteOrder.LITTLE_ENDIAN)
    /** How much is still unread. Nothing may be, once everything was taken out. */
    val left get() = b.remaining()
    fun i() = b.int
    fun flag() = b.int != 0
    fun l() = b.long
    fun d() = b.double
    fun f() = b.float
    fun raw() = ByteArray(b.int).also { a -> b.get(a) }
    fun s() = String(raw())
    fun <T> list(one: Unpack.() -> T): List<T> = List(b.int) { one() }
    fun floats() = FloatArray(b.int) { b.float }
    fun longs() = LongArray(b.int) { b.long }
}

/** The bridge to the C++ player. The functions marked Keep are called from there, on its own threads. */
@Keep
object Native {
    @SuppressLint("StaticFieldLeak") // the application, which lives as long as the program
    private lateinit var app: Context
    @Volatile var listener: ((Int, String) -> Unit)? = null

    fun load(context: Context) {
        if (::app.isInitialized) return
        app = context.applicationContext
        System.loadLibrary("hemplayer")
    }

    @JvmStatic external fun visualsOpen(assets: android.content.res.AssetManager, folder: ByteArray, version: ByteArray)
    /** A place on the screen to draw on, or no more of it. Letting go comes back only when nothing draws there any more. */
    @JvmStatic external fun visualsShow(surface: android.view.Surface, on: Boolean)
    @JvmStatic private external fun call(what: Int, message: ByteArray): ByteArray

    fun ask(what: Do, message: Pack = Pack()): Unpack {
        val u = Unpack(call(what.ordinal, message.bytes()))
        if (u.i() != 0) throw PlayerProblem(u.s())
        return u
    }

    @Keep @JvmStatic fun onEvent(kind: Int, text: ByteArray) { listener?.invoke(kind, String(text)) }

    /** What is inside a folder picked in the phone's chooser. */
    @Keep @JvmStatic fun listFolder(folder: ByteArray): ByteArray? {
        val uri = Uri.parse(String(folder))
        val id = if (DocumentsContract.isDocumentUri(app, uri)) DocumentsContract.getDocumentId(uri) else DocumentsContract.getTreeDocumentId(uri)
        val kids = DocumentsContract.buildChildDocumentsUriUsingTree(uri, id)
        val want = arrayOf(DocumentsContract.Document.COLUMN_DOCUMENT_ID, DocumentsContract.Document.COLUMN_DISPLAY_NAME, DocumentsContract.Document.COLUMN_MIME_TYPE,
            DocumentsContract.Document.COLUMN_SIZE, DocumentsContract.Document.COLUMN_LAST_MODIFIED)
        val p = Pack()
        app.contentResolver.query(kids, want, null, null, null)?.use { c ->
            p.i(c.count)
            while (c.moveToNext()) {
                p.s(DocumentsContract.buildDocumentUriUsingTree(uri, c.getString(0)).toString()).s(c.getString(1) ?: "")
                    .i(c.getString(2) == DocumentsContract.Document.MIME_TYPE_DIR).l(if (c.isNull(3)) 0 else c.getLong(3)).l(if (c.isNull(4)) 0 else c.getLong(4) / 1000)
            }
        } ?: return null
        return p.bytes()
    }

    /** Where the files are that the phone itself lists as a ringtone, notification, alarm or recording, and not also as music. */
    @Keep @JvmStatic fun notMusic(): ByteArray {
        val kinds = listOfNotNull("is_ringtone", "is_notification", "is_alarm", if (Build.VERSION.SDK_INT >= 31) "is_recording" else null).joinToString(" OR ") { "$it=1" }
        val all = ArrayList<String>()
        @Suppress("DEPRECATION") val path = android.provider.MediaStore.Audio.Media.DATA
        try {
            app.contentResolver.query(android.provider.MediaStore.Audio.Media.EXTERNAL_CONTENT_URI, arrayOf(path), "($kinds) AND (is_music IS NULL OR is_music=0)", null, null)?.use { c ->
                while (c.moveToNext()) c.getString(0)?.let(all::add)
            }
        } catch (e: RuntimeException) { android.util.Log.w("HEM", "the phone's own list", e) } // not allowed to look: the folders alone decide
        return Pack().i(all.size).also { p -> all.forEach(p::s) }.bytes()
    }

    @Keep @JvmStatic fun openFile(uri: ByteArray, mode: ByteArray): Int =
        app.contentResolver.openFileDescriptor(Uri.parse(String(uri)), String(mode))?.detachFd() ?: -1

    /** Android 14 can hand a USB device each song's own samples with nothing mixed in. Gives the bits it takes, or 0. Rate 0 turns it off. */
    @Keep @JvmStatic fun straight(rate: Int): Int {
        if (Build.VERSION.SDK_INT < 34) return 0
        val audio = app.getSystemService(AudioManager::class.java)
        val music = AudioAttributes.Builder().setUsage(AudioAttributes.USAGE_MEDIA).build()
        val usb = audio.getAudioDevicesForAttributes(music).firstOrNull { it.type == AudioDeviceInfo.TYPE_USB_DEVICE || it.type == AudioDeviceInfo.TYPE_USB_HEADSET } ?: return 0
        if (rate == 0) { audio.clearPreferredMixerAttributes(music, usb); return 0 }
        val bits = mapOf(AudioFormat.ENCODING_PCM_32BIT to 32, AudioFormat.ENCODING_PCM_24BIT_PACKED to 24, AudioFormat.ENCODING_PCM_16BIT to 16)
        val best = audio.getSupportedMixerAttributes(usb).filter { it.mixerBehavior == AudioMixerAttributes.MIXER_BEHAVIOR_BIT_PERFECT && it.format.sampleRate == rate && it.format.channelCount == 2 && it.format.encoding in bits }
            .maxByOrNull { bits.getValue(it.format.encoding) }
        if (best == null || !audio.setPreferredMixerAttributes(music, usb, best)) { audio.clearPreferredMixerAttributes(music, usb); return 0 }
        return bits.getValue(best.format.encoding)
    }

    // ---- the straight way to a USB DAC
    /** Hands over an opened DAC: file, name, what it says about itself, volume. Or -1 and the reason. */
    @Keep @JvmStatic fun usbOpen(): ByteArray = Dac.open(app).bytes()
    @Keep @JvmStatic fun usbHeld(message: ByteArray?) = Dac.held(message)

    // ---- internet stations
    private class Line(val c: HttpURLConnection, val stream: InputStream)

    @Keep @JvmStatic fun webOpen(url: ByteArray, offset: Long, agent: ByteArray, timeoutMs: Int): Any? {
        var at = URL(String(url))
        repeat(8) {
            val c = at.openConnection() as HttpURLConnection
            c.instanceFollowRedirects = false // followed here, because the phone does not go from http to https by itself
            c.connectTimeout = timeoutMs
            c.readTimeout = timeoutMs
            c.setRequestProperty("User-Agent", String(agent))
            c.setRequestProperty("Icy-MetaData", "1")
            c.setRequestProperty("Accept-Encoding", "identity")
            if (offset > 0) c.setRequestProperty("Range", "bytes=$offset-")
            val code = c.responseCode
            if (code in 300..399) {
                val next = c.getHeaderField("Location") ?: return null
                c.disconnect()
                at = URI(at.toString()).resolve(next).toURL()
                if (at.protocol != "http" && at.protocol != "https") return null
                return@repeat
            }
            if (code !in 200..299 || (offset > 0 && code != 206)) { c.disconnect(); return null }
            return Line(c, c.inputStream)
        }
        return null
    }
    @Keep @JvmStatic fun webRead(line: Any, into: ByteArray, most: Int): Int = (line as Line).stream.read(into, 0, most).coerceAtLeast(0)
    @Keep @JvmStatic fun webHeader(line: Any, name: ByteArray): ByteArray = ((line as Line).c.getHeaderField(String(name)) ?: "").toByteArray()
    @Keep @JvmStatic fun webClose(line: Any) = (line as Line).c.disconnect()
}
