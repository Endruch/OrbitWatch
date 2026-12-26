package com.orbitwatch.android.protocol

import java.nio.ByteBuffer
import java.nio.ByteOrder
import java.util.zip.CRC32

object Op {
    const val HELLO = 1
    const val LIST = 2
    const val BEGIN = 3
    const val DATA = 4
    const val FINISH = 5
    const val ABORT = 6
    const val REMOVE = 7
    const val USE = 8
    const val FORMAT = 9
    const val CALLS_INFO = 0x20
    const val CALLS_BEGIN = 0x21
    const val CALLS_PUT = 0x22
    const val CALLS_END = 0x23
    const val RING = 0x24
    const val COVER = 0x25
    const val TALK = 0x26
    const val HANGUP_RESULT = 0x27
    const val DIAL = 0x28
    const val DIAL_RESULT = 0x29
    const val REJECT = 0x2A
    const val REJECT_RESULT = 0x2B
    const val COVER_NOW = 0x2C
    const val HANGUP = 0x2D
    const val CALL_DO = 0x2E
    const val TIME = 0x30
    const val TIME_ASK = 0x31
    const val STYLE = 0x40
    const val STYLE_GET = 0x41
    const val PLAYER = 0x50
    const val PLAYER_DO = 0x51
    const val LANG_BEGIN = 0x60
    const val LANG_PUT = 0x61
    const val LANG_END = 0x62
    const val NOTES_INFO = 0x70
    const val NOTES_LIST = 0x71
    const val NOTES_PICS = 0x72
    const val ITEM_BEGIN = 0x73
    const val ITEM_PUT = 0x74
    const val ITEM_END = 0x75
    const val NOTE_DO = 0x78
    const val NOTE_DONE = 0x79
    const val ANSWER = 0x80
}

object Status {
    const val OK = 0
    const val BAD_REQUEST = 1
    const val BAD_OP = 2
    const val NO_STORE = 3
    const val NO_SPACE = 4
    const val TOO_BIG = 5
    const val NO_UPLOAD = 6
    const val BAD_OFFSET = 7
    const val INCOMPLETE = 8
    const val BAD_SUM = 9
    const val BAD_PACKAGE = 10
    const val NOT_FOUND = 11
    const val FLASH = 12
    const val FULL = 13
}

const val FRAME_MOST = 253
const val PACKAGE_MOST = 768 * 1024

class LinkLost(message: String) : Exception(message)

class WatchRefused(val op: Int, val status: Int, val reason: String) : Exception("op $op: status $status $reason")

data class Hello(
    val protocol: Int,
    val engine: Int,
    val flags: Int,
    val frame: Int,
    val window: Int,
    val total: Long,
    val free: Long,
    val packageMost: Long,
    val faces: Int,
    val facesMost: Int,
    val firmware: String,
    val apps: Int,
    val appsMost: Int,
    val themes: Int,
    val themesMost: Int,
) {
    val ready get() = flags and 1 != 0
    val styles get() = engine >= 3
    val foreignData get() = flags and 2 != 0
    val safeMode get() = flags and 4 != 0
}

enum class Kind { FACE, APP, THEME }

data class Installed(
    val id: String,
    val name: String,
    val version: Long,
    val size: Long,
    val kind: Kind,
    val shown: Boolean,
    val error: String,
)

data class DialRequest(val id: Long, val number: String)

enum class DialResult { STARTED, OFF, NO_PERMISSION, UNKNOWN, BUSY, FAILED }

data class Cover(val silence: Boolean, val reply: Boolean) {
    val flags get() = (if (silence) 1 else 0) or (if (reply) 2 else 0)

    companion object {
        fun of(flags: Int) = Cover(flags and 1 != 0, flags and 2 != 0)
    }
}

data class RejectRequest(val id: Long, val call: Int, val reply: Boolean)

enum class RingDo(val code: Int) { ANSWER(1), SILENCE(2) }

data class RingRequest(val id: Long, val call: Int, val what: RingDo)

enum class PlayerDo { PLAY, PAUSE, NEXT, PREVIOUS, SEEK }

data class PlayerRequest(val what: PlayerDo, val track: Int, val at: Long)

data class PlayerNow(
    val track: Int,
    val runs: Boolean,
    val previous: Boolean,
    val next: Boolean,
    val seek: Boolean,
    val at: Long,
    val length: Long,
    val speed: Int,
    val title: String,
    val artist: String,
    val coming: String,
    val read: Long,
) {
    fun same(o: PlayerNow): Boolean {
        if (copy(at = 0, read = 0) != o.copy(at = 0, read = 0)) return false
        val moved = if (runs) (o.read - read) * speed / 100 else 0
        return kotlin.math.abs(at + moved - o.at) < DRIFT
    }

    fun packed(room: Int): ByteArray {
        val flags = 1 or (if (runs) 2 else 0) or (if (previous) 4 else 0) or (if (next) 8 else 0) or (if (seek) 16 else 0)
        val out = Bytes().u8(flags).u32(track).u32(at.toInt()).u32(length.toInt()).u16(speed)
        var left = room - out.bytes.size - 3
        for ((words, most) in listOf(title to 95, artist to 63, coming to 63)) {
            val b = cut(words.filterNot { it.isISOControl() }, minOf(most, left))
            left -= b.size
            out.u8(b.size).raw(b)
        }
        return out.bytes
    }

    private companion object {
        const val DRIFT = 1000
    }
}

data class HangupRequest(val id: Long, val call: Int)

enum class TalkState { OVER, DIALING, TALKING, UNKNOWN }

enum class RejectResult { DONE, GONE, NO_PERMISSION, FAILED, UNSENT }

data class CallsInfo(val version: Int, val flags: Int, val revision: Long, val held: Int, val most: Int, val numberMost: Int, val nameMost: Int)

enum class CallKind(val code: Int) { INCOMING(1), OUTGOING(2), MISSED(3), REJECTED(4) }

data class CallEntry(val kind: CallKind, val localSeconds: Long, val number: String, val name: String) {
    fun packed(room: Int, numberMost: Int, nameMost: Int): ByteArray {
        val digits = if (number.length <= numberMost && number.all { it.code in 0x20..0x7E }) number.toByteArray(Charsets.US_ASCII) else ByteArray(0)
        val words = cut(name.filterNot { it.isISOControl() }, minOf(nameMost, 255, room - 7 - digits.size))
        return ByteBuffer.allocate(7 + digits.size + words.size).order(ByteOrder.LITTLE_ENDIAN)
            .put(kind.code.toByte()).putInt(localSeconds.toInt())
            .put(digits.size.toByte()).put(digits)
            .put(words.size.toByte()).put(words)
            .array()
    }
}

internal fun cut(s: String, most: Int): ByteArray {
    val out = java.io.ByteArrayOutputStream()
    var i = 0
    while (i < s.length) {
        val c = s.codePointAt(i)
        i += Character.charCount(c)
        if (c in 0xD800..0xDFFF) continue
        val b = String(Character.toChars(c)).toByteArray()
        if (out.size() + b.size > most) break
        out.write(b)
    }
    return out.toByteArray()
}

class Words(val tag: String, val bytes: ByteArray) {
    companion object {
        fun of(bytes: ByteArray) = Words(String(bytes).lineSequence().first().substringAfter("lang=").trim(), bytes)
    }
}

fun revisionOf(entries: List<ByteArray>): Int {
    val crc = CRC32()
    entries.forEach { crc.update(it) }
    return crc.value.toInt().let { if (it == 0) 1 else it }
}

internal class Reader(b: ByteArray, from: Int = 0) {
    private val b = ByteBuffer.wrap(b, from, b.size - from).order(ByteOrder.LITTLE_ENDIAN)
    val left get() = b.remaining()
    fun u8() = b.get().toInt() and 0xFF
    fun u16() = b.getShort().toInt() and 0xFFFF
    fun u32() = b.getInt().toLong() and 0xFFFFFFFFL
    fun rest() = ByteArray(b.remaining()).also { b.get(it) }
    fun string(): String {
        val n = u8()
        val s = ByteArray(n)
        b.get(s)
        return String(s, Charsets.US_ASCII)
    }
}

internal fun hello(b: ByteArray): Hello {
    val r = Reader(b)
    val protocol = r.u8()
    val engine = r.u8()
    val flags = r.u8()
    val frame = r.u16()
    val window = r.u8()
    val total = r.u32()
    val free = r.u32()
    val most = r.u32()
    val faces = r.u8()
    val facesMost = r.u8()
    val firmware = r.string()
    val apps = if (r.left >= 2) r.u8() else 0
    val appsMost = if (r.left >= 1) r.u8() else 0
    val themes = if (r.left >= 2) r.u8() else 0
    val themesMost = if (r.left >= 1) r.u8() else 0
    return Hello(protocol, engine, flags, frame, window, total, free, most, faces, facesMost, firmware, apps, appsMost, themes, themesMost)
}

internal class ListEntry(val total: Int, val revision: Int, val item: Installed)

internal fun listEntry(b: ByteArray): ListEntry {
    val r = Reader(b)
    val total = r.u8()
    val revision = r.u8()
    val flags = r.u8()
    val version = r.u32()
    val size = r.u32()
    val id = r.string()
    val name = r.string()
    val error = if (r.left > 0) r.string() else ""
    val kind = if (flags and 8 != 0) Kind.THEME else if (flags and 4 != 0) Kind.APP else Kind.FACE
    return ListEntry(total, revision, Installed(id, name, version, size, kind, flags and 1 != 0, if (flags and 2 != 0) error.ifEmpty { "error" } else ""))
}
