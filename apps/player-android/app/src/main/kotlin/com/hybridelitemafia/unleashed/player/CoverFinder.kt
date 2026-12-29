// HEM Unleashed. Copyright (C) 2026 Hybrid Elite Mafia. GPL-3.0-or-later.
package com.hybridelitemafia.unleashed.player

import java.io.IOException
import java.net.HttpURLConnection
import java.net.URI
import java.net.URL
import java.net.URLEncoder
import org.json.JSONException
import org.json.JSONObject

/** Looks for album covers in MusicBrainz and the Cover Art Archive. Both are free and need no account. Only runs when the listener asks. */
object CoverFinder {
    class Find(val id: String, val title: String, val artist: String, val year: String)
    class Busy : IOException("The cover library is busy. Try again in a minute")

    // Tests put their own small server here.
    @Volatile var albums = "https://musicbrainz.org/ws/2/release-group"
    @Volatile var pictures = "https://coverartarchive.org/release-group"
    @Volatile var restMs = 1500L // they allow one question a second

    private fun get(address: String, most: Int): ByteArray? {
        var at = URL(address)
        repeat(6) {
            val c = at.openConnection() as HttpURLConnection
            try {
                c.instanceFollowRedirects = false
                c.connectTimeout = 15_000; c.readTimeout = 20_000
                c.setRequestProperty("User-Agent", "UnleashedPlayer/${BuildConfig.VERSION_NAME}")
                val code = c.responseCode
                when {
                    code in 300..399 -> { at = URI(at.toString()).resolve(c.getHeaderField("Location") ?: return null).toURL(); if (at.protocol != "https" && at.protocol != "http") return null }
                    code == 404 -> return null
                    code == 503 || code == 429 -> throw Busy()
                    code != 200 -> throw IOException("The cover library said $code")
                    else -> {
                        val o = java.io.ByteArrayOutputStream(); val b = ByteArray(16384)
                        c.inputStream.use { i -> while (true) { val n = i.read(b); if (n < 0) break; o.write(b, 0, n); if (o.size() > most) throw IOException("That picture is too big") } }
                        return o.toByteArray()
                    }
                }
            } finally { c.disconnect() }
        }
        return null
    }
    private fun patient(address: String, most: Int): ByteArray? {
        repeat(3) { try { return get(address, most) } catch (_: Busy) { Thread.sleep(restMs * (it + 1)) } }
        return get(address, most)
    }
    private fun phrase(s: String) = "\"" + s.replace("\\", "\\\\").replace("\"", "\\\"") + "\""

    /** Slow: asks the internet. Throws IOException with words for the listener. */
    fun find(album: String, artist: String): List<Find> {
        val q = listOf("releasegroup" to album, "artist" to artist).filter { it.second.isNotBlank() }.joinToString(" AND ") { (k, v) -> "$k:${phrase(v.trim())}" }
        if (q.isEmpty()) return emptyList()
        val text = patient("$albums?query=${URLEncoder.encode(q, "UTF-8")}&fmt=json&limit=12", 4 shl 20) ?: return emptyList()
        try {
            val all = JSONObject(String(text)).optJSONArray("release-groups") ?: return emptyList()
            return (0 until all.length()).map { all.getJSONObject(it) }.map { g ->
                val by = g.optJSONArray("artist-credit")
                Find(g.getString("id"), g.optString("title"), (0 until (by?.length() ?: 0)).joinToString("") { i -> by!!.getJSONObject(i).let { it.optString("name") + it.optString("joinphrase") } }, g.optString("first-release-date").take(4))
            }
        } catch (_: JSONException) { throw IOException("The cover library sent something unreadable") }
    }
    /** size: 250, 500 or 1200. Null when that album has no picture there. */
    fun picture(f: Find, size: Int): ByteArray? = patient("$pictures/${URLEncoder.encode(f.id, "UTF-8")}/front-$size", 12 shl 20)?.takeIf { it.size > 4 && (it[0] == 0xFF.toByte() || it[0] == 0x89.toByte()) }
}
