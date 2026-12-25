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
import com.orbitwatch.android.protocol.LinkLost
import com.orbitwatch.android.protocol.Status
import com.orbitwatch.android.protocol.Style
import com.orbitwatch.android.protocol.WatchClient
import com.orbitwatch.android.protocol.WatchEvent
import com.orbitwatch.android.protocol.WatchRefused
import com.orbitwatch.android.protocol.WatchTheme
import com.orbitwatch.android.protocol.Words
import kotlinx.coroutines.CoroutineScope
import kotlinx.coroutines.Job
import kotlinx.coroutines.channels.Channel
import kotlinx.coroutines.coroutineScope
import kotlinx.coroutines.delay
import kotlinx.coroutines.launch
import kotlinx.coroutines.sync.Mutex
import kotlinx.coroutines.sync.withLock
import java.time.Instant
import java.time.ZoneId
import java.util.TimeZone

class Session private constructor(private val context: Context, private val scope: CoroutineScope, private val client: WatchClient, private val dialer: Dialer) {
    companion object {
        private const val PROTOCOL = 1

        suspend fun run(context: Context, link: GattLink, dialer: Dialer) = coroutineScope {
            val s = Session(context, this, WatchClient(link, this), dialer)
            try {
                s.go()
            } finally {
                if (Hub.session === s) Hub.session = null
                Hub.update { h -> h.copy(transfer = h.transfer?.let { if (it.phase == Phase.SENDING) it.copy(phase = Phase.WAITING) else it }) }
            }
        }
    }

    private val work = Mutex()
    private val callsWanted = Channel<Unit>(Channel.CONFLATED)
    private val timeWanted = Channel<Unit>(Channel.CONFLATED)
    private val stylesWanted = Channel<Unit>(Channel.CONFLATED)
    private val stylesKnown = mutableSetOf<String>()
    private val wordsWanted = Channel<Unit>(Channel.CONFLATED)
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
        timeWanted.trySend(Unit)
        scope.launch { for (u in wordsWanted) quietly("language") { work.withLock { sendWords() } } }
        wordsWanted.trySend(Unit)
        refresh()
        quietly("theme") { readTheme() }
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

    private suspend fun readTheme() {
        val theme = try {
            client.theme()
        } catch (e: WatchRefused) {
            if (e.status != Status.BAD_OP) throw e
            null
        }
        Hub.update { it.copy(theme = theme) }
    }

    suspend fun setTheme(t: WatchTheme) = work.withLock {
        client.setTheme(t)
        readTheme()
    }

    fun callsChanged() {
        callsWanted.trySend(Unit)
    }

    fun timeChanged() {
        timeWanted.trySend(Unit)
    }

    fun languageChanged() {
        wordsWanted.trySend(Unit)
    }

    suspend fun syncAll() {
        work.withLock {
            sendTime()
            refresh()
            readTheme()
        }
        wordsWanted.trySend(Unit)
        callsWanted.trySend(Unit)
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
        val shown = { Hub.state.value.items.any { p.same(it) && (it.app || it.shown) } }
        if (t.phase == Phase.CHECKING && shown()) return phase(Phase.DONE, p.bytes.size)
        val hello = Hub.state.value.hello ?: return
        try {
            phase(Phase.SENDING)
            client.install(p.id, p.app, p.bytes, hello, { phase(Phase.SENDING, it) }, { phase(Phase.CHECKING) })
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
