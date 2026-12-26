package com.orbitwatch.android.link

import android.content.Context
import android.util.Log
import com.orbitwatch.android.Hub
import com.orbitwatch.android.Link
import com.orbitwatch.android.R
import com.orbitwatch.android.Phase
import com.orbitwatch.android.Transfer
import com.orbitwatch.android.Trouble
import com.orbitwatch.android.phone.Calls
import com.orbitwatch.android.phone.Dialer
import com.orbitwatch.android.phone.Notes
import com.orbitwatch.android.phone.Pictures
import com.orbitwatch.android.phone.Players
import com.orbitwatch.android.phone.Ringer
import com.orbitwatch.android.phone.Ringing
import com.orbitwatch.android.phone.Talking
import com.orbitwatch.android.phone.Talks
import com.orbitwatch.android.protocol.Cover
import com.orbitwatch.android.protocol.Item
import com.orbitwatch.android.protocol.Kind
import com.orbitwatch.android.protocol.LinkLost
import com.orbitwatch.android.protocol.NotesInfo
import com.orbitwatch.android.protocol.PlayerNow
import com.orbitwatch.android.protocol.RejectRequest
import com.orbitwatch.android.protocol.RejectResult
import com.orbitwatch.android.protocol.Status
import com.orbitwatch.android.protocol.Style
import com.orbitwatch.android.protocol.WatchClient
import com.orbitwatch.android.protocol.WatchEvent
import com.orbitwatch.android.protocol.WatchRefused
import com.orbitwatch.android.protocol.Words
import kotlinx.coroutines.CoroutineScope
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.Job
import kotlinx.coroutines.async
import kotlinx.coroutines.channels.Channel
import kotlinx.coroutines.coroutineScope
import kotlinx.coroutines.delay
import kotlinx.coroutines.launch
import kotlinx.coroutines.sync.Mutex
import kotlinx.coroutines.sync.withLock
import kotlinx.coroutines.withContext
import java.time.Instant
import java.time.ZoneId
import java.util.TimeZone

class Session private constructor(private val context: Context, private val scope: CoroutineScope, private val client: WatchClient, private val dialer: Dialer, private val ringer: Ringer) {
    companion object {
        private const val PROTOCOL = 1
        private const val EARLY = 4

        suspend fun run(context: Context, link: GattLink, dialer: Dialer, ringer: Ringer) = coroutineScope {
            val s = Session(context, this, WatchClient(link, this), dialer, ringer)
            try {
                s.go()
            } finally {
                if (Hub.session === s) Hub.session = null
                Hub.update { h -> h.copy(cover = null, transfer = h.transfer?.let { if (it.phase == Phase.SENDING) it.copy(phase = Phase.WAITING) else it }) }
            }
        }
    }

    private val work = Mutex()
    private val callsWanted = Channel<Unit>(Channel.CONFLATED)
    private val notesWanted = Channel<Unit>(Channel.CONFLATED)
    private val timeWanted = Channel<Unit>(Channel.CONFLATED)
    private val stylesWanted = Channel<Unit>(Channel.CONFLATED)
    private val stylesKnown = mutableSetOf<String>()
    private val wordsWanted = Channel<Unit>(Channel.CONFLATED)
    private val ringWanted = Channel<Unit>(Channel.CONFLATED)
    private var rung: Ringing? = null
    private val talkWanted = Channel<Unit>(Channel.CONFLATED)
    private var talked: Talking? = null
    private val playerWanted = Channel<Unit>(Channel.CONFLATED)
    private var sending: Job? = null

    private suspend fun go() {
        val hello = client.hello()
        if (hello.protocol != PROTOCOL) {
            Hub.update { it.copy(link = Link.INCOMPATIBLE, hello = hello) }
            for (e in client.events) Unit
            throw LinkLost("the link is lost")
        }
        Hub.session = this
        scope.launch { for (u in timeWanted) quietly("time") { sendTime() } }
        scope.launch { zoneChanges() }
        scope.launch {
            if (!covers()) return@launch
            for (u in ringWanted) quietly("ringing") { ring() }
        }
        ringWanted.trySend(Unit)
        scope.launch { for (u in talkWanted) quietly("the call") { talk() } }
        talkWanted.trySend(Unit)
        scope.launch { players() }
        playerWanted.trySend(Unit)
        timeWanted.trySend(Unit)
        scope.launch { for (u in wordsWanted) quietly("language") { work.withLock { sendWords() } } }
        wordsWanted.trySend(Unit)
        scope.launch { notes() }
        notesWanted.trySend(Unit)
        refresh()
        Hub.update { it.copy(link = Link.READY) }
        scope.launch {
            for (u in callsWanted) {
                quietly("calls") { work.withLock { sendCalls() } }
                delay(1500)
            }
        }
        if (hello.styles) scope.launch { for (u in stylesWanted) quietly("styles") { styles() } }
        stylesWanted.trySend(Unit)
        callsWanted.trySend(Unit)
        transferWanted()
        for (e in client.events) when (e) {
            is WatchEvent.TimeAsk -> timeWanted.trySend(Unit)
            is WatchEvent.Note -> scope.launch { quietly("a button") { client.noteResult(e.request.request, Notes.answer(context, e.request)) } }
            is WatchEvent.Reject -> scope.launch { quietly("reject") { reject(e.request) } }
            is WatchEvent.Ringing -> scope.launch { quietly("a ringing call") { client.rejectResult(e.request.id, ringer.act(e.request)) } }
            is WatchEvent.Hangup -> scope.launch { quietly("hang up") { client.hangupResult(e.request.id, Talks.hangUp(context, e.request)) } }
            is WatchEvent.Player -> Players.act(context, e.request)
            is WatchEvent.CoverNow -> Hub.update { it.copy(cover = e.cover) }
            is WatchEvent.Dial -> scope.launch { quietly("dial") { client.dialResult(e.request.id, dialer.answer(e.request)) } }
        }
        throw LinkLost("the link is lost")
    }

    private suspend fun quietly(what: String, f: suspend () -> Unit) {
        try {
            f()
        } catch (e: WatchRefused) {
            Log.w(GattLink.TAG, "$what: ${e.message}")
        } catch (e: LinkLost) {
            Log.w(GattLink.TAG, "$what: ${e.message}")
        }
    }

    private suspend fun covers(): Boolean {
        try {
            val cover = client.cover()
            Hub.update { it.copy(cover = cover) }
            return true
        } catch (e: WatchRefused) {
            if (e.status != Status.BAD_OP) Log.w(GattLink.TAG, "cover: ${e.message}")
        } catch (e: LinkLost) {
            Log.w(GattLink.TAG, "cover: ${e.message}")
        }
        return false
    }

    private suspend fun ring() {
        val call = ringer.now
        val before = rung
        rung = call
        if (before != null && before.id != call?.id) client.ringOver(before.id)
        if (call == null || call == before) return
        client.ring(call.id, call.number, nameOf(call.number), call.quiet)
    }

    private suspend fun nameOf(number: String) =
        if (Hub.store.calls.names && number.isNotEmpty()) withContext(Dispatchers.IO) { Calls.contact(context, number) }.orEmpty() else ""

    private suspend fun talk() {
        val call = Talks.now
        val before = talked
        talked = call
        if (before != null && before.id != call?.id) client.talkOver(before.id)
        if (call == null || call == before) return
        val name = nameOf(call.number)
        val seconds = if (call.since > 0) ((System.currentTimeMillis() - call.since) / 1000).toInt().coerceAtLeast(0) else 0
        client.talk(call.id, call.state, seconds, call.number, name)
    }

    fun talkChanged() {
        talkWanted.trySend(Unit)
    }

    private suspend fun players() {
        var told = false
        var before: PlayerNow? = null
        for (u in playerWanted) {
            val now = Players.now(context)
            if (told && (now === before || now != null && before?.same(now) == true)) continue
            try {
                client.player(now)
                told = true
                before = now
            } catch (e: WatchRefused) {
                if (e.status == Status.BAD_OP) return
                Log.w(GattLink.TAG, "the player: ${e.message}")
            } catch (e: LinkLost) {
                Log.w(GattLink.TAG, "the player: ${e.message}")
            }
            delay(150)
        }
    }

    fun playerChanged() {
        playerWanted.trySend(Unit)
    }

    private suspend fun reject(r: RejectRequest) {
        val call = ringer.now
        val result = ringer.reject(r)
        val words = Hub.store.reply ?: context.getString(R.string.call_reply_default)
        val text = if (result == RejectResult.DONE && r.reply && call != null) Hub.scope.async { ringer.text(call, words) } else null
        client.rejectResult(r.id, result)
        if (text?.await() == false) client.rejectResult(r.id, RejectResult.UNSENT)
    }

    fun ringChanged() {
        ringWanted.trySend(Unit)
    }

    fun coverWanted(c: Cover) {
        scope.launch {
            quietly("cover") {
                val cover = client.cover(c)
                Hub.update { it.copy(cover = cover) }
            }
        }
    }

    private suspend fun zoneChanges() {
        while (true) {
            val now = Instant.now()
            val next = ZoneId.systemDefault().rules.nextTransition(now)?.instant ?: return
            val left = next.toEpochMilli() - now.toEpochMilli()
            delay(minOf(left + 1000, 3_600_000))
            if (Instant.now() >= next) timeWanted.trySend(Unit)
        }
    }

    private suspend fun sendTime() {
        val taken = client.sendTime { System.currentTimeMillis().let { it + TimeZone.getDefault().getOffset(it) } }
        Hub.update { it.copy(timeTaken = taken) }
    }

    private suspend fun sendWords() {
        val words = Words.of(context.applicationContext.resources.openRawResource(R.raw.watch).use { it.readBytes() })
        try {
            if (client.sendWords(words)) Log.i(GattLink.TAG, "language: ${words.tag} sent")
        } catch (e: WatchRefused) {
            if (e.status != Status.BAD_OP) throw e
        }
    }

    private suspend fun sendCalls() {
        val info = try {
            client.callsInfo()
        } catch (e: WatchRefused) {
            if (e.status == Status.BAD_OP) return
            throw e
        }
        val set = Hub.store.calls
        val on = set.log && Calls.allowed(context)
        if (!on && info.held == 0) {
            dialer.known = emptySet()
            return Hub.update { it.copy(callsSent = null) }
        }
        val log = if (on) Calls.read(context, info.most, set.names) else emptyList()
        dialer.known = log.map { it.number }.filter { it.isNotEmpty() }.toSet()
        client.sendCalls(log, info)
        Hub.update { it.copy(callsSent = if (on) log.size else null) }
    }

    private suspend fun notes() {
        val info = try {
            client.notesInfo()
        } catch (e: WatchRefused) {
            if (e.status != Status.BAD_OP) Log.w(GattLink.TAG, "notifications: ${e.message}")
            return
        } catch (e: LinkLost) {
            Log.w(GattLink.TAG, "notifications: ${e.message}")
            return
        }
        val pictures = Pictures(context.applicationContext, info.line, info.icon)
        for (u in notesWanted) {
            var done = false
            quietly("notifications") {
                sendNotes(info, pictures)
                done = true
            }
            if (!done) {
                delay(3000)
                notesWanted.trySend(Unit)
            }
            delay(300)
        }
    }

    private suspend fun sendNotes(info: NotesInfo, pictures: Pictures) {
        val set = Hub.store.notes
        if (!set.on || !Notes.allowed(context)) {
            client.notesList(emptyList())
            return Hub.update { it.copy(notesSent = null) }
        }
        val words = set.phrases ?: context.applicationContext.resources.getStringArray(R.array.phrases).toList()
        val now = withContext(Dispatchers.Default) { Notes.read(context.applicationContext, info, set, words, pictures) } ?: return
        give(now.phrases.item)
        val need = client.notesList(now.notes.map { it.item })
        Notes.sent(now.alerts - need)
        val icons = now.notes.map { it.note.icon }.filter { it != 0 }.toSet()
        val texts = now.phrases.pictures + now.notes.flatMap { it.pictures.entries }.associate { it.key to it.value }
        val missing = client.missingPictures((icons + texts.keys).toList()).toMutableSet()
        suspend fun picture(id: Int) {
            if (!missing.remove(id)) return
            withContext(Dispatchers.Default) { texts[id]?.let { pictures.text(id, it) } ?: pictures.iconItem(id) }?.let { give(it) }
        }
        for (n in now.notes.filter { it.note.id in need }.sortedByDescending { it.note.id in now.alerts }) {
            if (n.note.icon != 0) picture(n.note.icon)
            n.pictures.keys.take(EARLY).forEach { picture(it) }
            give(n.item, n.note.id in now.alerts, n.note.id in now.hushed)
            Notes.sent(setOf(n.note.id))
            if (newer()) return
        }
        Hub.update { it.copy(notesSent = now.notes.size) }
        for (id in missing.toList()) {
            if (newer()) return
            picture(id)
        }
    }

    private fun newer() = notesWanted.tryReceive().isSuccess.also { if (it) notesWanted.trySend(Unit) }

    private suspend fun give(item: Item, alert: Boolean = false, hushed: Boolean = false) {
        try {
            client.sendItem(item, alert, hushed)
        } catch (e: WatchRefused) {
            Log.w(GattLink.TAG, "${item.kind} of ${item.bytes.size}: ${e.message}")
        }
    }

    fun notesChanged() {
        notesWanted.trySend(Unit)
    }

    private suspend fun styles() {
        for (id in Hub.state.value.faces.map { it.id }) work.withLock {
            if (Hub.state.value.faces.none { it.id == id }) return@withLock
            quietly("style of $id") {
                if (id in Hub.unsent.value) {
                    val style = Hub.styleOf(id)
                    client.sendStyle(id, style.packed())
                    Hub.styleSent(id, style)
                    stylesKnown += id
                } else if (stylesKnown.add(id)) Style.read(client.style(id))?.let { Hub.styleLearned(id, it) }
            }
        }
    }

    fun stylesChanged() {
        stylesWanted.trySend(Unit)
    }

    private suspend fun refresh() = Hub.learned(client.hello(), client.list())

    fun callsChanged() {
        callsWanted.trySend(Unit)
    }

    fun timeChanged() {
        timeWanted.trySend(Unit)
    }

    fun languageChanged() {
        wordsWanted.trySend(Unit)
        notesWanted.trySend(Unit)
    }

    suspend fun syncAll() {
        work.withLock {
            sendTime()
            refresh()
        }
        wordsWanted.trySend(Unit)
        callsWanted.trySend(Unit)
        notesWanted.trySend(Unit)
    }

    suspend fun use(id: String) = work.withLock {
        client.use(id)
        refresh()
    }

    suspend fun remove(id: String) = work.withLock {
        client.remove(id)
        refresh()
    }

    fun transferWanted() {
        if (sending?.isActive == true) return
        val t = Hub.state.value.transfer?.takeIf { it.going } ?: return
        sending = scope.launch { work.withLock { send(t) } }
    }

    private suspend fun send(t: Transfer) {
        val p = t.pack
        fun phase(phase: Phase, sent: Int? = null, trouble: Trouble? = null) = Hub.update { s ->
            val now = s.transfer
            if (now?.pack !== p) s else s.copy(transfer = now.copy(phase = phase, sent = sent ?: now.sent, trouble = trouble))
        }
        val shown = { Hub.state.value.items.any { p.same(it) && (it.kind == Kind.APP || it.shown) } }
        if (t.phase == Phase.CHECKING && shown()) return phase(Phase.DONE, p.bytes.size)
        val hello = Hub.state.value.hello ?: return
        try {
            phase(Phase.SENDING)
            client.install(p.id, p.kind, p.bytes, hello, { phase(Phase.SENDING, it) }, { phase(Phase.CHECKING) })
            refresh()
            stylesWanted.trySend(Unit)
            phase(Phase.DONE, p.bytes.size)
        } catch (e: WatchRefused) {
            Log.w(GattLink.TAG, "install ${p.id}: ${e.message}")
            phase(Phase.FAILED, trouble = Trouble.Refused(e.status, e.reason))
        } catch (e: LinkLost) {
            Log.w(GattLink.TAG, "install ${p.id}: ${e.message}")
        }
    }

    fun cancelTransfer() {
        val was = sending ?: return
        sending = null
        scope.launch {
            was.cancel()
            was.join()
            quietly("abort") { client.abort() }
            quietly("list") { work.withLock { refresh() } }
            transferWanted()
        }
    }
}
