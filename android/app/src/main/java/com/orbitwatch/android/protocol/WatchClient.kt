package com.orbitwatch.android.protocol

import kotlinx.coroutines.CompletableDeferred
import kotlinx.coroutines.CoroutineScope
import kotlinx.coroutines.channels.Channel
import kotlinx.coroutines.channels.ReceiveChannel
import kotlinx.coroutines.launch
import kotlinx.coroutines.sync.Mutex
import kotlinx.coroutines.sync.withLock
import kotlinx.coroutines.withTimeoutOrNull
import java.nio.ByteBuffer
import java.nio.ByteOrder
import java.security.MessageDigest
import java.util.concurrent.ConcurrentHashMap
import java.util.concurrent.atomic.AtomicInteger
import java.util.zip.CRC32
import kotlin.random.Random

interface FrameLink {
    val frame: Int
    val inbox: ReceiveChannel<ByteArray>
    suspend fun send(frame: ByteArray)
}

sealed interface WatchEvent {
    data class Dial(val request: DialRequest) : WatchEvent
    data class Reject(val request: RejectRequest) : WatchEvent
    data class Ringing(val request: RingRequest) : WatchEvent
    data class Hangup(val request: HangupRequest) : WatchEvent
    data class CoverNow(val cover: Cover) : WatchEvent
    data class Player(val request: PlayerRequest) : WatchEvent
    data object TimeAsk : WatchEvent
    data class Note(val request: NoteRequest) : WatchEvent
}

class WatchClient(private val link: FrameLink, scope: CoroutineScope) {
    private class Waiting(val op: Int) {
        val answer = CompletableDeferred<ByteArray>()
    }

    private val seq = AtomicInteger(Random.nextInt(256))
    private val waiting = ConcurrentHashMap<Int, Waiting>()
    private val dataAnswers = Channel<ByteArray>(Channel.UNLIMITED)
    private val turn = Mutex()
    private val happened = Channel<WatchEvent>(Channel.UNLIMITED)
    val events: ReceiveChannel<WatchEvent> = happened

    init {
        scope.launch {
            try {
                for (f in link.inbox) take(f)
            } finally {
                val lost = LinkLost("the link is lost")
                happened.close()
                dataAnswers.close(lost)
                waiting.values.forEach { it.answer.completeExceptionally(lost) }
            }
        }
    }

    private fun take(f: ByteArray) {
        if (f.size < 2) return
        val op = f[0].toInt() and 0xFF
        when {
            op == Op.DIAL -> dial(f)?.let { happened.trySend(WatchEvent.Dial(it)) }
            op == Op.REJECT -> reject(f)?.let { happened.trySend(WatchEvent.Reject(it)) }
            op == Op.CALL_DO -> ringRequest(f)?.let { happened.trySend(WatchEvent.Ringing(it)) }
            op == Op.HANGUP -> if (f.size == 10) Reader(f, 2).let { happened.trySend(WatchEvent.Hangup(HangupRequest(it.u32(), it.u32().toInt()))) }
            op == Op.COVER_NOW -> if (f.size == 3) happened.trySend(WatchEvent.CoverNow(Cover.of(f[2].toInt())))
            op == Op.PLAYER_DO -> playerRequest(f)?.let { happened.trySend(WatchEvent.Player(it)) }
            op == Op.TIME_ASK -> happened.trySend(WatchEvent.TimeAsk)
            op == Op.NOTE_DO -> noteRequest(f)?.let { happened.trySend(WatchEvent.Note(it)) }
            f.size < 3 -> Unit
            op == Op.DATA or Op.ANSWER -> dataAnswers.trySend(f)
            else -> waiting[f[1].toInt() and 0xFF]?.takeIf { it.op or Op.ANSWER == op }?.answer?.complete(f)
        }
    }

    private fun dial(f: ByteArray): DialRequest? {
        if (f.size < 7 || f.size != 7 + (f[6].toInt() and 0xFF)) return null
        val r = Reader(f, 2)
        return DialRequest(r.u32(), r.string())
    }

    private fun reject(f: ByteArray): RejectRequest? {
        if (f.size != 11) return null
        val r = Reader(f, 2)
        return RejectRequest(r.u32(), r.u32().toInt(), r.u8() != 0)
    }

    private fun ringRequest(f: ByteArray): RingRequest? {
        if (f.size != 11) return null
        val r = Reader(f, 2)
        val id = r.u32()
        val call = r.u32().toInt()
        val code = r.u8()
        return RingDo.entries.find { it.code == code }?.let { RingRequest(id, call, it) }
    }

    private fun playerRequest(f: ByteArray): PlayerRequest? {
        if (f.size != 11) return null
        val r = Reader(f, 2)
        val what = PlayerDo.entries.getOrNull(r.u8()) ?: return null
        return PlayerRequest(what, r.u32().toInt(), r.u32())
    }

    private fun noteRequest(f: ByteArray): NoteRequest? {
        if (f.size != 21) return null
        val r = Reader(f, 2)
        return NoteRequest(r.u32(), r.u32().toInt(), r.u32().toInt(), r.u8(), r.u8(), r.u8(), r.u32().toInt())
    }

    private fun nextSeq() = seq.incrementAndGet() and 0xFF

    private suspend fun ask(op: Int, body: ByteArray, timeout: Long, tries: Int, fine: Set<Int>): Pair<Int, ByteArray> {
        val n = nextSeq()
        val w = Waiting(op)
        waiting[n] = w
        try {
            repeat(tries) { attempt ->
                link.send(byteArrayOf(op.toByte(), n.toByte()) + body)
                val a = withTimeoutOrNull(timeout) { w.answer.await() } ?: return@repeat
                val status = a[2].toInt() and 0xFF
                if (status in fine) return status to a.copyOfRange(3, a.size)
                if (attempt > 0 && op == Op.REMOVE && status == Status.NOT_FOUND) return Status.OK to ByteArray(0)
                throw WatchRefused(op, status, words(a))
            }
        } finally {
            waiting.remove(n, w)
        }
        throw LinkLost("no answer to $op")
    }

    private fun words(a: ByteArray): String {
        val n = if (a.size > 4) a[3].toInt() and 0xFF else 0
        return if (n > 0 && a.size >= 4 + n) String(a, 4, n, Charsets.US_ASCII) else ""
    }

    private suspend fun call(op: Int, body: ByteArray = ByteArray(0), timeout: Long = 1500, tries: Int = 4, fine: Set<Int> = setOf(Status.OK)) =
        turn.withLock { ask(op, body, timeout, tries, fine) }

    suspend fun hello() = hello(call(Op.HELLO).second)

    suspend fun list(): List<Installed> {
        repeat(5) {
            val out = mutableListOf<Installed>()
            var revision = -1
            while (true) {
                val (status, b) = call(Op.LIST, byteArrayOf(out.size.toByte()), fine = setOf(Status.OK, Status.NOT_FOUND))
                if (status == Status.NOT_FOUND) return out
                val e = listEntry(b)
                if (revision >= 0 && e.revision != revision) return@repeat
                revision = e.revision
                out += e.item
                if (out.size == e.total) return out
            }
        }
        throw LinkLost("the list keeps changing")
    }

    private fun id(id: String) = byteArrayOf(id.length.toByte()) + id.toByteArray(Charsets.US_ASCII)

    suspend fun use(id: String) {
        call(Op.USE, id(id), timeout = 12_000, tries = 2)
    }

    suspend fun remove(id: String) {
        call(Op.REMOVE, id(id), timeout = 12_000, tries = 2)
    }

    suspend fun style(id: String): ByteArray {
        val name = id(id)
        var all = ByteArray(0)
        while (true) {
            val at = ByteBuffer.allocate(2).order(ByteOrder.LITTLE_ENDIAN).putShort(all.size.toShort()).array()
            val r = Reader(call(Op.STYLE_GET, name + at).second)
            val size = r.u16()
            val got = r.rest()
            all += got
            if (all.size >= size) return all
            if (got.isEmpty()) throw LinkLost("the style is cut short")
        }
    }

    suspend fun sendStyle(id: String, style: ByteArray) {
        val name = id(id)
        val room = minOf(link.frame, FRAME_MOST) - 6 - name.size
        var at = 0
        repeat(64) {
            val n = minOf(room, style.size - at)
            val body = ByteBuffer.allocate(name.size + 4 + n).order(ByteOrder.LITTLE_ENDIAN).put(name).putShort(style.size.toShort()).putShort(at.toShort()).put(style, at, n).array()
            at = Reader(call(Op.STYLE, body, timeout = 4000, fine = setOf(Status.OK, Status.BAD_OFFSET)).second).u16()
            if (at >= style.size) return
        }
        throw LinkLost("the style does not go through")
    }

    suspend fun abort() {
        call(Op.ABORT)
    }

    suspend fun install(id: String, kind: Kind, pack: ByteArray, hello: Hello, progress: (Int) -> Unit, checking: () -> Unit) = turn.withLock {
        val one = setOf(Status.OK)
        val name = id(id)
        val begin = ByteBuffer.allocate(37 + name.size).order(ByteOrder.LITTLE_ENDIAN)
            .put(kind.ordinal.toByte()).putInt(pack.size).put(MessageDigest.getInstance("SHA-256").digest(pack)).put(name).array()
        var at = Reader(ask(Op.BEGIN, begin, 4000, 4, one).second).u32().toInt()
        progress(at)
        while (true) {
            at = data(pack, at, hello, progress)
            checking()
            val (status, b) = ask(Op.FINISH, ByteArray(0), 12_000, 3, setOf(Status.OK, Status.INCOMPLETE))
            if (status == Status.OK) break
            at = Reader(b).u32().toInt()
        }
    }

    private suspend fun data(pack: ByteArray, from: Int, hello: Hello, progress: (Int) -> Unit): Int {
        val room = minOf(hello.frame, link.frame, FRAME_MOST) - 6
        val window = maxOf(1, hello.window - 1) * room
        while (dataAnswers.tryReceive().isSuccess) Unit
        var at = from
        var sent = from
        var back = -1
        var quiet = 0
        while (at < pack.size) {
            while (sent < pack.size && sent - at < window) {
                val n = minOf(room, pack.size - sent)
                link.send(
                    ByteBuffer.allocate(6 + n).order(ByteOrder.LITTLE_ENDIAN)
                        .put(Op.DATA.toByte()).put(nextSeq().toByte()).putInt(sent).put(pack, sent, n).array()
                )
                sent += n
            }
            val a = withTimeoutOrNull(1500) { dataAnswers.receive() }
            if (a == null) {
                if (++quiet > 6) throw LinkLost("no answer to the data")
                sent = at
                back = -1
                continue
            }
            val status = a[2].toInt() and 0xFF
            if (status != Status.OK && status != Status.BAD_OFFSET) throw WatchRefused(Op.DATA, status, words(a))
            if (a.size < 7) continue
            val got = Reader(a, 3).u32().toInt()
            if (got > at) {
                at = got
                quiet = 0
                sent = maxOf(sent, at)
                progress(at)
            }
            if (status == Status.BAD_OFFSET && back != got) {
                sent = got
                back = got
            }
        }
        return at
    }

    suspend fun callsInfo(): CallsInfo {
        val r = Reader(call(Op.CALLS_INFO).second)
        return CallsInfo(r.u8(), r.u8(), r.u32(), r.u8(), r.u8(), r.u8(), r.u8())
    }

    suspend fun sendCalls(entries: List<CallEntry>, info: CallsInfo): Int {
        val room = minOf(link.frame, FRAME_MOST) - 3
        val packed = entries.take(info.most).map { it.packed(room, info.numberMost, info.nameMost) }
        val revision = ByteBuffer.allocate(4).order(ByteOrder.LITTLE_ENDIAN).putInt(revisionOf(packed)).array()
        val first = call(Op.CALLS_BEGIN, revision + packed.size.toByte()).second[0].toInt() and 0xFF
        var at = first
        while (at < packed.size) {
            var body = byteArrayOf(at.toByte())
            var next = at
            while (next < packed.size && body.size - 1 + packed[next].size <= room) body += packed[next++]
            at = call(Op.CALLS_PUT, body, fine = setOf(Status.OK, Status.BAD_OFFSET)).second[0].toInt() and 0xFF
        }
        call(Op.CALLS_END, revision)
        return packed.size - first
    }

    suspend fun dialResult(id: Long, result: DialResult) {
        val body = ByteBuffer.allocate(5).order(ByteOrder.LITTLE_ENDIAN).putInt(id.toInt()).put(result.ordinal.toByte()).array()
        ask(Op.DIAL_RESULT, body, 1000, 4, setOf(Status.OK, Status.NOT_FOUND))
    }

    suspend fun cover(change: Cover? = null): Cover {
        val body = change?.let { byteArrayOf(it.flags.toByte()) } ?: ByteArray(0)
        return Cover.of(Reader(ask(Op.COVER, body, 1500, 4, one).second).u8())
    }

    private fun Bytes.who(number: String, name: String) = apply {
        val digits = if (number.length <= 31 && number.all { it.code in 0x20..0x7E }) number.toByteArray(Charsets.US_ASCII) else ByteArray(0)
        val words = cut(name.filterNot { it.isISOControl() }, 95)
        u8(digits.size).raw(digits).u8(words.size).raw(words)
    }

    suspend fun ring(call: Int, number: String, name: String, quiet: Boolean) {
        ask(Op.RING, Bytes().u8(if (quiet) 3 else 1).u32(call).who(number, name).bytes, 1000, 4, one)
    }

    suspend fun talk(call: Int, state: TalkState, seconds: Int, number: String, name: String) {
        ask(Op.TALK, Bytes().u8(state.ordinal).u32(call).u32(seconds).who(number, name).bytes, 1000, 4, one)
    }

    suspend fun talkOver(call: Int) {
        ask(Op.TALK, Bytes().u8(TalkState.OVER.ordinal).u32(call).bytes, 1000, 4, one)
    }

    suspend fun hangupResult(id: Long, result: RejectResult) {
        ask(Op.HANGUP_RESULT, Bytes().u32(id.toInt()).u8(result.ordinal).bytes, 1000, 4, setOf(Status.OK, Status.NOT_FOUND))
    }

    suspend fun ringOver(call: Int) {
        ask(Op.RING, Bytes().u8(0).u32(call).bytes, 1000, 4, one)
    }

    suspend fun rejectResult(id: Long, result: RejectResult) {
        ask(Op.REJECT_RESULT, Bytes().u32(id.toInt()).u8(result.ordinal).bytes, 1000, 4, setOf(Status.OK, Status.NOT_FOUND))
    }

    suspend fun player(now: PlayerNow?) {
        ask(Op.PLAYER, now?.packed(minOf(link.frame, FRAME_MOST) - 2) ?: byteArrayOf(0), 1000, 4, one)
    }

    private val one = setOf(Status.OK)

    suspend fun notesInfo(): NotesInfo {
        val r = Reader(ask(Op.NOTES_INFO, ByteArray(0), 1500, 4, one).second)
        return NotesInfo(r.u8(), r.u8(), r.u8(), r.u16(), r.u16(), r.u8(), r.u8(), r.u8())
    }

    suspend fun notesList(items: List<Item>): Set<Int> {
        val b = Bytes().u8(items.size)
        items.forEach { b.u32(it.id).u32(it.sum) }
        val need = Reader(ask(Op.NOTES_LIST, b.bytes, 1500, 4, one).second).u32()
        return items.indices.filter { need shr it and 1L != 0L }.map { items[it].id }.toSet()
    }

    suspend fun missingPictures(ids: List<Int>): List<Int> = ids.chunked(60).flatMap { part ->
        val b = Bytes().u8(part.size)
        part.forEach { b.u32(it) }
        val need = ask(Op.NOTES_PICS, b.bytes, 1500, 4, one).second
        part.filterIndexed { i, _ -> need[i shr 3].toInt() shr (i and 7) and 1 != 0 }
    }

    suspend fun sendItem(item: Item, alert: Boolean = false, hushed: Boolean = false) {
        val head = Bytes().u8(item.kind.ordinal).u32(item.id).u32(item.sum).bytes
        val room = minOf(link.frame, FRAME_MOST) - 4
        val b = item.bytes
        var at = Reader(ask(Op.ITEM_BEGIN, head + Bytes().u16(b.size).bytes, 1500, 4, one).second).u16()
        while (at < b.size) {
            val part = Bytes().u16(at).raw(b.copyOfRange(at, minOf(b.size, at + room))).bytes
            at = Reader(ask(Op.ITEM_PUT, part, 1500, 4, setOf(Status.OK, Status.BAD_OFFSET)).second).u16()
        }
        ask(Op.ITEM_END, head + byteArrayOf(if (!alert) 0 else if (hushed) 3 else 1), 1500, 4, one)
    }

    suspend fun noteResult(request: Long, result: NoteResult) {
        ask(Op.NOTE_DONE, Bytes().u32(request.toInt()).u8(result.ordinal).bytes, 1000, 4, setOf(Status.OK, Status.NOT_FOUND))
    }

    suspend fun sendWords(words: Words): Boolean {
        val b = words.bytes
        val crc = CRC32().apply { update(b) }.value.toInt()
        val sum = ByteBuffer.allocate(4).order(ByteOrder.LITTLE_ENDIAN).putInt(crc).array()
        val tag = words.tag.toByteArray(Charsets.US_ASCII)
        val begin = ByteBuffer.allocate(7 + tag.size).order(ByteOrder.LITTLE_ENDIAN).putShort(b.size.toShort()).putInt(crc).put(tag.size.toByte()).put(tag).array()
        val room = minOf(link.frame, FRAME_MOST) - 4
        var at = Reader(call(Op.LANG_BEGIN, begin).second).u16()
        if (at == b.size) return false
        while (at < b.size) {
            val n = minOf(room, b.size - at)
            val part = ByteBuffer.allocate(2 + n).order(ByteOrder.LITTLE_ENDIAN).putShort(at.toShort()).put(b, at, n).array()
            at = Reader(call(Op.LANG_PUT, part, fine = setOf(Status.OK, Status.BAD_OFFSET)).second).u16()
        }
        call(Op.LANG_END, sum, timeout = 4000)
        return true
    }

    suspend fun sendTime(localMillis: () -> Long): Boolean {
        var last: LinkLost? = null
        repeat(4) {
            val now = localMillis()
            val body = ByteBuffer.allocate(6).order(ByteOrder.LITTLE_ENDIAN).putInt((now / 1000).toInt()).putShort((now % 1000).toShort()).array()
            try {
                return ask(Op.TIME, body, 1500, 1, setOf(Status.OK)).second[0].toInt() == 1
            } catch (e: LinkLost) {
                last = e
            }
        }
        throw last!!
    }
}
