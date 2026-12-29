// HEM Unleashed. GPL-3.0-or-later.
package com.hybridelitemafia.unleashed.soundtest

/** Finds an app's sound session numbers in the text of the system's audio report. */
object Sessions {
    private val line = Regex("""u/pid:(\d+)/\d+ state:(\w+).*?sessionId:(\d+)""")

    fun parse(report: String, uid: Int): Set<Int> = report.lineSequence()
        .filter { "AudioPlaybackConfiguration" in it }
        .mapNotNull { line.find(it) }
        .filter { it.groupValues[1].toInt() == uid && it.groupValues[2] != "released" }
        .map { it.groupValues[3].toInt() }
        .filter { it > 0 }
        .toSet()

    /** Works only with the special permission. Null when the phone says no. */
    fun ask(uid: Int): Set<Int>? = try {
        val p = ProcessBuilder("/system/bin/dumpsys", "audio").redirectErrorStream(true).start()
        val text = p.inputStream.bufferedReader().use { it.readText() }
        p.waitFor()
        if ("AudioPlaybackConfiguration" in text) parse(text, uid) else null
    } catch (_: java.io.IOException) {
        null
    }
}
