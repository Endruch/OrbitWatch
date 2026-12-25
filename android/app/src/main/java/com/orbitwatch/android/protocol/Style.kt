package com.orbitwatch.android.protocol

import java.io.ByteArrayOutputStream
import java.nio.BufferUnderflowException
import java.nio.ByteBuffer
import java.nio.ByteOrder

const val STYLE_MOST = 1280
const val ADDED_MOST = 8
const val WORDS_MOST = 40
val SCALES = 50..200
private const val STYLE_VERSION = 1
private val PLACES = -600..1100

data class Look(val hidden: Boolean = false, val scale: Int = 100, val dx: Int = 0, val dy: Int = 0)

enum class AddKind { TIME, SECONDS, DATE, WEEKDAY, DAY, BATTERY, BLUETOOTH, TEXT }

data class Added(val kind: AddKind, val x: Int, val y: Int, val color: Int, val scale: Int = 100, val words: String = "")

data class Style(val parts: Map<String, Look> = emptyMap(), val colors: Map<String, Int> = emptyMap(), val adds: List<Added> = emptyList()) {
    val plain get() = parts.all { it.value == Look() } && colors.isEmpty() && adds.isEmpty()

    fun look(part: String) = parts[part] ?: Look()

    fun packed(): ByteArray {
        if (plain) return ByteArray(0)
        val out = ByteArrayOutputStream()
        fun u8(v: Int) = out.write(v)
        fun place(v: Int) = v.coerceIn(PLACES).let { u8(it and 0xFF); u8(it shr 8 and 0xFF) }
        fun rgb(c: Int) = intArrayOf(c shr 16, c shr 8, c).forEach { u8(it and 0xFF) }
        fun text(s: String) = s.toByteArray().let { u8(it.size); out.write(it) }
        u8(STYLE_VERSION)
        val moved = parts.filter { it.value != Look() }
        u8(moved.size)
        for ((name, l) in moved) {
            text(name)
            u8(if (l.hidden) 1 else 0)
            u8(l.scale.coerceIn(SCALES))
            place(l.dx)
            place(l.dy)
        }
        u8(colors.size)
        for ((name, c) in colors) {
            text(name)
            rgb(c)
        }
        u8(adds.size)
        for (a in adds) {
            u8(a.kind.ordinal + 1)
            u8(a.scale.coerceIn(SCALES))
            place(a.x)
            place(a.y)
            rgb(a.color)
            text(fitted(a.words))
        }
        return out.toByteArray()
    }

    companion object {
        fun fitted(s: String): String {
            val out = StringBuilder()
            var room = WORDS_MOST
            var i = 0
            while (i < s.length) {
                val c = s.codePointAt(i)
                i += Character.charCount(c)
                if (Character.isISOControl(c) || c in 0xD800..0xDFFF) continue
                val one = String(Character.toChars(c))
                room -= one.toByteArray().size
                if (room < 0) break
                out.append(one)
            }
            return out.toString()
        }

        fun read(bytes: ByteArray): Style? {
            if (bytes.isEmpty()) return Style()
            val b = ByteBuffer.wrap(bytes).order(ByteOrder.LITTLE_ENDIAN)
            fun u8() = b.get().toInt() and 0xFF
            fun rgb() = u8() shl 16 or (u8() shl 8) or u8()
            fun text() = ByteArray(u8()).also { b.get(it) }.toString(Charsets.UTF_8)
            return try {
                if (u8() != STYLE_VERSION) return null
                val parts = List(u8()) { text() to Look(u8() and 1 != 0, u8(), b.getShort().toInt(), b.getShort().toInt()) }.toMap()
                val colors = List(u8()) { text() to rgb() }.toMap()
                val adds = List(u8()) {
                    val kind = AddKind.entries.getOrNull(u8() - 1) ?: return null
                    val scale = u8()
                    val x = b.getShort().toInt()
                    val y = b.getShort().toInt()
                    Added(kind, x, y, rgb(), scale, text())
                }
                if (b.hasRemaining()) null else Style(parts, colors, adds)
            } catch (_: BufferUnderflowException) {
                null
            }
        }
    }
}
