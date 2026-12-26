package com.orbitwatch.android.data

import org.json.JSONException
import org.json.JSONObject
import kotlin.math.roundToInt

private const val SOLID = 0xFF shl 24

private fun mix(a: Int, b: Int, part: Float): Int {
    fun one(shift: Int): Int {
        val x = a shr shift and 0xFF
        val y = b shr shift and 0xFF
        return (x + (y - x) * part).roundToInt() shl shift
    }
    return SOLID or one(16) or one(8) or one(0)
}

data class Look(
    val bg: Int, val pane: Int, val shade: Int, val off: Int, val ink: Int, val dim: Int, val accent: Int, val tint: Int, val second: Int,
) {
    val quiet get() = mix(dim, ink, 0.13f)
    val track get() = mix(off, ink, 0.08f)
    val line get() = mix(pane, off, 0.25f)
    val link get() = mix(accent, ink, 0.28f)
    val forWatch get() = listOf(bg, pane, shade, off, ink, dim, accent, tint).map { it and 0xFFFFFF }

    fun written(): String = JSONObject().apply { KEYS.zip(listOf(bg, pane, shade, off, ink, dim, accent, tint, second)).forEach { (k, c) -> put(k, "#%06X".format(c and 0xFFFFFF)) } }.toString()

    companion object {
        private val KEYS = listOf("background", "panel", "sheet", "off", "text", "dim", "accent", "tint", "second")
        val OWN = of(listOf(0x000000, 0x1C1E22, 0x101114, 0x3A3C42, 0xF1F4EF, 0xA0AABA, 0x4C8DFF, 0x1E3358, 0xFF9F43))

        private fun of(c: List<Int>) = c.map { SOLID or it }.let { Look(it[0], it[1], it[2], it[3], it[4], it[5], it[6], it[7], it[8]) }

        fun read(json: String): Look {
            val o = JSONObject(json)
            fun color(key: String) = o.getString(key).removePrefix("#").toIntOrNull(16) ?: throw JSONException(key)
            return of(KEYS.map { if (it == "second" && !o.has(it)) color("accent") else color(it) })
        }
    }
}
