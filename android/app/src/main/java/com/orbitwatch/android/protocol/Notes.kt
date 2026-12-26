package com.orbitwatch.android.protocol

import java.io.ByteArrayOutputStream
import java.util.zip.CRC32

const val PIC_MARK = 0xE000
const val RICH_PICS = 64
const val NOTE_CLEARABLE = 1
const val NOTE_QUIET = 2

data class NotesInfo(val version: Int, val flags: Int, val most: Int, val noteMost: Int, val itemMost: Int, val line: Int, val icon: Int, val held: Int)

enum class ItemKind { NOTE, PICTURE, PHRASES }

class Item(val kind: ItemKind, val id: Int, val bytes: ByteArray) {
    val sum = crcOf(bytes)
}

class Picture(val width: Int, val height: Int, val color: Boolean, val pixels: ByteArray, val alpha: ByteArray) {
    fun item(id: Int) = Item(ItemKind.PICTURE, id, byteArrayOf(width.toByte(), height.toByte(), if (color) 1 else 0, 0) + pixels + alpha)

    companion object {
        fun of(width: Int, height: Int, color: Boolean, argb: IntArray): Picture {
            val pixels = ByteArray(if (color) argb.size * 2 else 0)
            val alpha = ByteArray((argb.size + 1) / 2)
            argb.forEachIndexed { i, c ->
                val a = ((c ushr 24) * 15 + 127) / 255
                alpha[i shr 1] = (alpha[i shr 1].toInt() or if (i and 1 == 0) a shl 4 else a).toByte()
                if (!color) return@forEachIndexed
                val v = (c shr 19 and 31 shl 11) or (c shr 10 and 63 shl 5) or (c shr 3 and 31)
                pixels[i * 2] = (v shr 8).toByte()
                pixels[i * 2 + 1] = v.toByte()
            }
            return Picture(width, height, color, pixels, alpha)
        }
    }
}

data class PictureRef(val id: Int, val width: Int)

data class NoteAction(val label: String, val reply: Boolean)

data class Note(
    val id: Int, val at: Long, val color: Int, val icon: Int, val clearable: Boolean, val quiet: Boolean,
    val app: String, val title: String, val brief: String, val text: String, val actions: List<NoteAction>,
)

data class NoteRequest(val request: Long, val note: Int, val sum: Int, val what: Int, val action: Int, val phrase: Int, val phrases: Int) {
    companion object {
        const val CLEAR = 0
        const val PRESS = 1
        const val REPLY = 2
    }
}

enum class NoteResult { DONE, GONE, FAILED }

fun crcOf(b: ByteArray) = CRC32().apply { update(b) }.value.toInt()

fun idOf(s: String) = crcOf(s.toByteArray()).let { if (it == 0) 1 else it }

class RichWriter(private val picture: (String) -> PictureRef?) {
    private val refs = LinkedHashMap<String, Pair<Int, PictureRef>>()

    fun text(s: String, most: Int): ByteArray {
        val out = ByteArrayOutputStream()
        for (piece in Script.pieces(s)) {
            val b = if (piece.plain) piece.text.toByteArray() else mark(piece.text) ?: continue
            if (out.size() + b.size > most) {
                if (piece.plain) out.write(fitting(piece.text, most - out.size()))
                break
            }
            out.write(b)
        }
        return out.toByteArray()
    }

    private fun mark(s: String): ByteArray? {
        val at = refs[s]?.first ?: run {
            if (refs.size >= RICH_PICS) return null
            refs.size.also { n -> refs[s] = n to (picture(s) ?: return null) }
        }
        return String(Character.toChars(PIC_MARK + at)).toByteArray()
    }

    private fun fitting(s: String, most: Int): ByteArray {
        var end = s.length
        while (end > 0) {
            if (Character.isLowSurrogate(s.getOrElse(end) { ' ' })) end--
            val b = s.substring(0, end).toByteArray()
            if (b.size <= most) return b
            end--
        }
        return ByteArray(0)
    }

    val pictures get() = refs.entries.associate { it.value.second.id to it.key }

    fun table() = Bytes().apply {
        u8(refs.size)
        refs.values.forEach { (_, r) -> u32(r.id).u8(r.width) }
    }.bytes
}

class Bytes {
    private val out = ByteArrayOutputStream()
    val bytes: ByteArray get() = out.toByteArray()
    fun u8(v: Int) = apply { out.write(v) }
    fun u16(v: Int) = u8(v).u8(v shr 8)
    fun u24(v: Int) = u16(v).u8(v shr 16)
    fun u32(v: Int) = u16(v).u16(v shr 16)
    fun raw(b: ByteArray) = apply { out.write(b) }
}

class PackedNote(val note: Note, val item: Item, val pictures: Map<Int, String>)

fun Note.packed(most: Int, picture: (String) -> PictureRef?): PackedNote {
    val rich = RichWriter(picture)
    val plain = RichWriter { null }
    val name = plain.text(app, 60)
    val head = rich.text(title, 200)
    val lead = rich.text(brief, 200)
    val tail = Bytes().u8(actions.size)
    for (a in actions) plain.text(a.label, 60).let { tail.u8(if (a.reply) 1 else 0).u8(it.size).raw(it) }
    val fixed = 13 + RICH_PICS * 5 + 1 + name.size + 1 + head.size + 1 + lead.size + 2 + tail.bytes.size
    val body = rich.text(text, most - fixed)
    val b = Bytes().u8((if (clearable) NOTE_CLEARABLE else 0) or (if (quiet) NOTE_QUIET else 0)).u32(at.toInt()).u24(color).u32(icon)
        .raw(rich.table()).u8(name.size).raw(name).u8(head.size).raw(head).u8(lead.size).raw(lead).u16(body.size).raw(body).raw(tail.bytes)
    return PackedNote(this, Item(ItemKind.NOTE, id, b.bytes), rich.pictures)
}

class PackedPhrases(val phrases: List<String>, val item: Item, val pictures: Map<Int, String>)

fun packedPhrases(phrases: List<String>, picture: (String) -> PictureRef?): PackedPhrases {
    val rich = RichWriter(picture)
    val words = phrases.map { rich.text(it, 200) }
    val b = Bytes().raw(rich.table()).u8(words.size)
    words.forEach { b.u8(it.size).raw(it) }
    return PackedPhrases(phrases, Item(ItemKind.PHRASES, 0, b.bytes), rich.pictures)
}

object Script {
    class Piece(val text: String, val plain: Boolean)

    private val drawn = listOf(0x20..0x7E, 0xA0..0xFF, 0x400..0x45F, 0x490..0x491, 0x2010..0x2015, 0x2018..0x201E, 0x2026..0x2026, 0x2116..0x2116)

    fun drawn(c: Int) = c == 10 || drawn.any { c in it }

    private val joined = setOf(
        Character.UnicodeScript.ARABIC, Character.UnicodeScript.HEBREW, Character.UnicodeScript.DEVANAGARI, Character.UnicodeScript.BENGALI,
        Character.UnicodeScript.GURMUKHI, Character.UnicodeScript.GUJARATI, Character.UnicodeScript.TAMIL, Character.UnicodeScript.TELUGU,
        Character.UnicodeScript.KANNADA, Character.UnicodeScript.MALAYALAM, Character.UnicodeScript.SINHALA, Character.UnicodeScript.GREEK,
        Character.UnicodeScript.ARMENIAN, Character.UnicodeScript.GEORGIAN, Character.UnicodeScript.LATIN, Character.UnicodeScript.CYRILLIC,
    )

    fun tidy(s: String): String {
        val b = StringBuilder()
        var i = 0
        while (i < s.length) {
            val c = s.codePointAt(i)
            i += Character.charCount(c)
            when {
                c == 10 -> b.append('\n')
                c == 13 || c in 0xD800..0xDFFF || c in 0xE000..0xF8FF -> Unit
                c == 0x2028 || c == 0x2029 -> b.append('\n')
                Character.isISOControl(c) || (Character.isSpaceChar(c) && c != 0x20) -> b.append(' ')
                c in 0x200B..0x200C || c in 0x200E..0x200F || c in 0x202A..0x202E || c in 0x2060..0x2069 || c == 0xFEFF -> Unit
                else -> b.appendCodePoint(c)
            }
        }
        return b.toString().replace(Regex(" {2,}"), " ").replace(Regex(" ?\n ?"), "\n").replace(Regex("\n{3,}"), "\n\n").trim()
    }

    fun pieces(s: String): List<Piece> {
        val out = mutableListOf<Piece>()
        val run = StringBuilder()
        fun flush() {
            if (run.isNotEmpty()) out += Piece(run.toString(), true)
            run.clear()
        }
        for (word in clusters(s)) {
            if (word.codePoints().allMatch { drawn(it) }) run.append(word) else {
                flush()
                out += Piece(word, false)
            }
        }
        flush()
        return out
    }

    private fun letter(c: String) = c.codePointAt(0).let { Character.isLetter(it) && Character.UnicodeScript.of(it) in joined }

    private fun clusters(s: String): List<String> {
        val breaks = java.text.BreakIterator.getCharacterInstance(java.util.Locale.ROOT).apply { setText(s) }
        val all = mutableListOf<String>()
        var from = breaks.first()
        var to = breaks.next()
        while (to != java.text.BreakIterator.DONE) {
            all += s.substring(from, to)
            from = to
            to = breaks.next()
        }
        val glued = mutableListOf<String>()
        for (c in all) {
            val last = glued.lastOrNull()
            if (last != null && (last.endsWith('\u200D') || c.codePointAt(0) in 0x1F3FB..0x1F3FF || c.codePointAt(0) == 0xFE0F || c.codePointAt(0) == 0x200D)) glued[glued.size - 1] = last + c
            else glued += c
        }
        val out = mutableListOf<String>()
        var i = 0
        while (i < glued.size) {
            var end = i
            while (end < glued.size && letter(glued[end])) end++
            if (end == i) out += glued[i++]
            else {
                val word = glued.subList(i, end)
                if (word.all { w -> w.codePoints().allMatch { drawn(it) } }) out += word.joinToString("")
                else word.chunked(12).forEach { out += it.joinToString("") }
                i = end
            }
        }
        return out
    }
}
