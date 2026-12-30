// HEM Unleashed. Copyright (C) 2026 Hybrid Elite Mafia. GPL-3.0-or-later.
package com.hybridelitemafia.unleashed.player

import android.app.ActivityManager
import android.app.ApplicationExitInfo
import android.content.Context
import android.os.Build
import java.io.File

/** When the player closes by itself, this keeps the reason and shows it at the next start. It stays on the phone unless the listener shares it. */
object Trouble {
    private var set = false
    private fun file(c: Context) = File(c.filesDir, "trouble.txt")
    private fun seen(c: Context) = File(c.filesDir, "trouble.seen")
    private fun head() = "HEM Unleashed ${BuildConfig.VERSION_NAME}, ${Build.MANUFACTURER} ${Build.MODEL}, Android ${Build.VERSION.RELEASE} (${Build.VERSION.SDK_INT})"

    fun watch(c: Context) {
        if (set) return
        set = true
        val app = c.applicationContext
        val before = Thread.getDefaultUncaughtExceptionHandler()
        Thread.setDefaultUncaughtExceptionHandler { t, e ->
            try { file(app).writeText(tell(t.name, e)) } catch (_: Throwable) { /* nothing more can be done here */ }
            before?.uncaughtException(t, e)
        }
    }
    fun tell(thread: String, e: Throwable): String = buildString {
        appendLine(head()).appendLine("Thread: $thread")
        var x: Throwable? = e; var deep = 0
        while (x != null && deep++ < 4) {
            appendLine((if (deep > 1) "Because of " else "") + x.javaClass.name + ": " + (x.message ?: "").take(300))
            x.stackTrace.take(16).forEach { appendLine(" ${it.className}.${it.methodName}:${it.lineNumber}") }
            x = x.cause
        }
    }

    /** What happened since the last look, or null. Reads files, so not on the main thread. */
    fun last(c: Context): String? {
        val own = file(c).takeIf { it.exists() }?.let { f -> f.readText().also { f.delete() } }
        // What closed an older copy, before this one was put on, is no news about this one.
        val until = maxOf(seen(c).takeIf { it.exists() }?.readText()?.toLongOrNull() ?: 0, c.packageManager.getPackageInfo(c.packageName, 0).lastUpdateTime)
        seen(c).writeText("${System.currentTimeMillis()}")
        val old = if (Build.VERSION.SDK_INT >= 30) phone(c, until) else null
        return listOfNotNull(own, old).joinToString("\n").ifEmpty { null }
    }
    @androidx.annotation.RequiresApi(30)
    private fun phone(c: Context, until: Long): String? {
        val bad = setOf(ApplicationExitInfo.REASON_CRASH, ApplicationExitInfo.REASON_CRASH_NATIVE, ApplicationExitInfo.REASON_ANR)
        val all = c.getSystemService(ActivityManager::class.java).getHistoricalProcessExitReasons(null, 0, 16).filter { it.reason in bad && it.timestamp > until }
        if (all.isEmpty()) return null
        return buildString {
            appendLine("The phone's own list, ${head()}")
            all.take(5).forEach { appendLine("${java.text.SimpleDateFormat("MMM d HH:mm:ss", java.util.Locale.US).format(it.timestamp)} kind ${it.reason}, status ${it.status}: ${it.description ?: ""}") }
            all.firstOrNull { it.reason == ApplicationExitInfo.REASON_CRASH_NATIVE }?.let { x -> try { x.traceInputStream?.use { append(engine(it.readBytes())) } } catch (_: Exception) { appendLine("Its record could not be read") } }
        }
    }

    // ---- the phone's record of a crash in the engine: numbered fields, each a number or a run of bytes
    private class Field(val id: Int, val number: Long, val bytes: ByteArray?)
    private fun fields(b: ByteArray): List<Field> {
        var at = 0; val out = ArrayList<Field>()
        fun number(): Long { var v = 0L; var s = 0; while (true) { val x = b[at++].toLong(); v = v or ((x and 127) shl s); if (x >= 0) return v; s += 7 } }
        while (at < b.size) {
            val k = number(); val id = (k ushr 3).toInt()
            when ((k and 7).toInt()) {
                0 -> out += Field(id, number(), null)
                1 -> at += 8
                2 -> { val n = number().toInt(); out += Field(id, 0, b.copyOfRange(at, at + n)); at += n }
                5 -> at += 4
                else -> return out
            }
        }
        return out
    }
    private fun List<Field>.text(id: Int) = firstOrNull { it.id == id }?.bytes?.decodeToString() ?: ""
    private fun List<Field>.number(id: Int) = firstOrNull { it.id == id }?.number ?: 0
    fun engine(b: ByteArray): String = buildString {
        val all = fields(b); val tid = all.number(6)
        all.firstOrNull { it.id == 10 }?.bytes?.let { val s = fields(it); appendLine("Signal ${s.text(2)} ${s.text(4)}") }
        all.text(14).takeIf { it.isNotEmpty() }?.let { appendLine(it.take(300)) }
        val thread = all.filter { it.id == 16 }.mapNotNull { it.bytes?.let(::fields) }.firstOrNull { it.number(1) == tid }?.firstOrNull { it.id == 2 }?.bytes?.let(::fields) ?: return@buildString
        appendLine("Thread: ${thread.text(2)}")
        thread.filter { it.id == 4 }.take(20).forEach { val f = fields(it.bytes!!); appendLine(" ${f.text(6).substringAfterLast('/')} ${java.lang.Long.toHexString(f.number(1))} ${f.text(4).take(90)}") }
    }
}
