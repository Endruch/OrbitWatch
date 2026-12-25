package com.orbitwatch.android.data

import com.orbitwatch.android.protocol.WatchTheme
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
}

class ThemePack(val id: String, val name: String, val face: String, val look: Look)

private fun look(pane: Int, shade: Int, off: Int, dim: Int, accent: Int, tint: Int, second: Int) =
    Look(SOLID, SOLID or pane, SOLID or shade, SOLID or off, SOLID or 0xFFFFFF, SOLID or dim, SOLID or accent, SOLID or tint, SOLID or second)

val THEMES = listOf(
    ThemePack("orbit", "Orbit", "orbit", look(0x1C1E22, 0x101114, 0x3A3C42, 0x8A8F98, 0x4C8DFF, 0x1E3358, 0xFF9F43)),
    ThemePack("tide", "Tide", "lagoon", look(0x14211F, 0x0B1312, 0x2E403D, 0x86A09B, 0x3CC8B4, 0x164840, 0xFFB86B)),
    ThemePack("ember", "Ember", "redline", look(0x241A16, 0x140E0B, 0x463731, 0xA0928B, 0xFF7A45, 0x5C2C19, 0xFFD166)),
    ThemePack("taiga", "Taiga", "taiga", look(0x19211A, 0x0E130E, 0x354036, 0x8FA091, 0x7CC47F, 0x2D472E, 0xF2D98B)),
    ThemePack("peony", "Peony", "peony", look(0x241920, 0x150D12, 0x47353F, 0xA38F9A, 0xFF7FA0, 0x5C2E3A, 0xFFC857)),
    ThemePack("dusk", "Dusk", "afterglow", look(0x1E1A28, 0x110E18, 0x3D364C, 0x968EA6, 0xB18CFF, 0x40325C, 0xFF8FC7)),
    ThemePack("mono", "Mono", "digital", look(0x1E1E1E, 0x111111, 0x3C3C3C, 0x919191, 0x8E99A6, 0x33373C, 0xFFFFFF)),
)

val ACCENTS = listOf(0x4C8DFF, 0x3CC8B4, 0x7CC47F, 0xFF7A45, 0xFF7FA0, 0xB18CFF).map { SOLID or it }
val SECONDS = listOf(0xFF9F43, 0xFFD166, 0xFF8FC7, 0x8CE0C8, 0x9CC4FF, 0xFFFFFF).map { SOLID or it }

data class Choice(val id: String, val accent: Int? = null, val second: Int? = null) {
    val pack get() = THEMES.first { it.id == id }
    val look: Look
        get() {
            val l = pack.look
            return l.copy(accent = accent ?: l.accent, tint = if (accent == null) l.tint else mix(l.bg, accent, 0.36f), second = second ?: l.second)
        }
}

data class Before(val phone: Choice?, val watch: WatchTheme?, val face: String?)
