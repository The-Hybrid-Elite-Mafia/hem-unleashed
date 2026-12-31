// HEM Unleashed. Copyright (C) 2026 Hybrid Elite Mafia. GPL-3.0-or-later.
package com.hybridelitemafia.unleashed.equalizer

import android.content.Context
import org.json.JSONArray
import org.json.JSONObject

/** One of the looks. start: the part of full size it begins at. shiny: it has the 3D shine. */
class LookInfo(val id: String, val name: String, val start: Float, val shiny: Boolean)
/** One version of a look. */
class Version(val index: Int, val look: LookInfo, val number: Int, val mix: FloatArray) {
    val id = "${look.id}-$number"
    /** The 3D shine slider does something here. */
    val shines = look.shiny && mix[10] > 0
    val name = if (id == OWN) "My Big Rig 1" else if (number == 1) look.name else "${look.name} $number"
    companion object { const val OWN = "big-rig-7" /* the truck the owner saved himself */ }
}

/** The visuals engine in C++, and the list of what there is. */
object Visuals {
    init { System.loadLibrary("equalizer") }
    external fun make(): Long
    external fun free(h: Long)
    external fun show(h: Long, looks: Array<String>, numbers: IntArray, mixes: FloatArray, photoLooks: Array<String>, seed: Long)
    external fun votes(h: Long, liked: Array<String>, out: Array<String>)
    external fun like(h: Long, id: String)
    external fun nope(h: Long, id: String)
    external fun havePhoto(h: Long, on: Boolean)
    external fun onlyLiked(h: Long, on: Boolean)
    external fun peek(h: Long): String?
    external fun next(h: Long): String?
    external fun painter(h: Long, on: Boolean)
    external fun warm(h: Long, look: String, shader: String)
    external fun ready(h: Long, look: String): Boolean
    external fun use(h: Long, look: String): String
    external fun restore(h: Long, look: String, from: ByteArray): Boolean
    external fun photo(h: Long, rgba: ByteArray, width: Int, height: Int)
    external fun screen(h: Long, width: Int, height: Int)
    external fun scale(h: Long): Float
    external fun setScale(h: Long, v: Float, itself: Boolean)
    external fun calm(h: Long, on: Boolean)
    external fun draw(h: Long, item: Int, wave: ByteArray?, rate: Int, dt: Double, groove: Float, shine: Float): Float
    external fun move(h: Long, into: FloatArray)
    external fun build(look: String, shader: String, why: Array<String?>): ByteArray?

    @Volatile private var read: Pair<List<LookInfo>, List<Version>>? = null
    private fun all(c: Context) = read ?: synchronized(this) { read ?: load(c).also { read = it } }
    fun looks(c: Context) = all(c).first
    fun versions(c: Context) = all(c).second
    /** Without the ones that are no longer in the show. */
    fun known(c: Context, ids: Set<String>) = versions(c).count { it.id in ids }
    fun shader(c: Context, look: String) = c.assets.open("visuals/looks/$look.frag").use { String(it.readBytes()) }

    private fun load(c: Context): Pair<List<LookInfo>, List<Version>> {
        fun text(f: String) = c.assets.open("visuals/$f").use { String(it.readBytes()) }
        val looks = JSONArray(text("looks.json")).let { a -> List(a.length()) { a.getJSONObject(it) } }.map { LookInfo(it.getString("id"), it.getString("name"), it.getDouble("start").toFloat(), "H_shine" in text("looks/${it.getString("id")}.frag")) }
        val by = looks.associateBy { it.id }
        val show = JSONObject(text("show.json")).getJSONArray("show")
        return looks to List(show.length()) { i -> show.getJSONArray(i).let { r -> Version(i, by.getValue(r.getString(0)), r.getInt(1), FloatArray(11) { n -> if (n >= 9) r.optDouble(2 + n, 1.0).toFloat() /* groove and shine, left out when they are 1 */ else r.getDouble(2 + n).toFloat() }) } }
    }
}
