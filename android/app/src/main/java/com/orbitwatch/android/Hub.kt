package com.orbitwatch.android

import android.annotation.SuppressLint
import android.content.Context
import com.orbitwatch.android.data.CallSettings
import com.orbitwatch.android.data.Library
import com.orbitwatch.android.data.Look
import com.orbitwatch.android.data.NoteSettings
import com.orbitwatch.android.data.Package
import com.orbitwatch.android.data.Snapshot
import com.orbitwatch.android.data.Store
import com.orbitwatch.android.link.Companion
import com.orbitwatch.android.link.Session
import com.orbitwatch.android.link.WatchService
import com.orbitwatch.android.protocol.Cover
import com.orbitwatch.android.protocol.Hello
import com.orbitwatch.android.protocol.Installed
import com.orbitwatch.android.protocol.Kind
import com.orbitwatch.android.protocol.LinkLost
import com.orbitwatch.android.protocol.Style
import com.orbitwatch.android.protocol.WatchRefused
import com.orbitwatch.android.ui.Ink
import kotlinx.coroutines.CoroutineScope
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.SupervisorJob
import kotlinx.coroutines.flow.MutableStateFlow
import kotlinx.coroutines.flow.StateFlow
import kotlinx.coroutines.flow.combine
import kotlinx.coroutines.flow.distinctUntilChanged
import kotlinx.coroutines.flow.map
import kotlinx.coroutines.flow.update
import kotlinx.coroutines.launch

enum class Link { NONE, NO_PERMISSION, BLUETOOTH_OFF, WAITING, CONNECTING, READY, INCOMPATIBLE }

sealed interface Trouble {
    data class Refused(val status: Int, val reason: String) : Trouble
    data object Lost : Trouble
}

enum class Phase { WAITING, SENDING, CHECKING, DONE, FAILED }

data class Transfer(val pack: Package, val phase: Phase, val sent: Int = 0, val trouble: Trouble? = null) {
    val going get() = phase == Phase.WAITING || phase == Phase.SENDING || phase == Phase.CHECKING
}

data class WatchState(
    val paired: Boolean = false,
    val link: Link = Link.NONE,
    val hello: Hello? = null,
    val items: List<Installed> = emptyList(),
    val syncedAt: Long = 0,
    val battery: Int? = null,
    val timeTaken: Boolean? = null,
    val callsSent: Int? = null,
    val calls: CallSettings = CallSettings(),
    val cover: Cover? = null,
    val reply: String? = null,
    val notes: NoteSettings = NoteSettings(),
    val noteApps: Map<String, String> = emptyMap(),
    val notesSent: Int? = null,
    val transfer: Transfer? = null,
    val busy: String? = null,
    val trouble: Trouble? = null,
) {
    val ready get() = link == Link.READY
    val face get() = items.firstOrNull { it.shown && it.kind == Kind.FACE }
    val theme get() = items.firstOrNull { it.shown && it.kind == Kind.THEME }
    val faces get() = of(Kind.FACE)

    fun of(kind: Kind) = items.filter { it.kind == kind }
}

@SuppressLint("StaticFieldLeak")
object Hub {
    val scope = CoroutineScope(SupervisorJob() + Dispatchers.Main.immediate)
    private lateinit var context: Context
    lateinit var store: Store
        private set
    lateinit var library: Library
        private set
    private val now = MutableStateFlow(WatchState())
    val state: StateFlow<WatchState> = now
    var session: Session? = null
    private val looks = MutableStateFlow<Map<String, Style>>(emptyMap())
    val styles: StateFlow<Map<String, Style>> = looks
    private val waiting = MutableStateFlow<Set<String>>(emptySet())
    val unsent: StateFlow<Set<String>> = waiting

    fun begin(c: Context) {
        context = c.applicationContext
        store = Store(context)
        library = Library(context, store)
        looks.value = store.styles
        waiting.value = store.unsent
        val s = store.snapshot
        val paired = store.address != null
        now.value = WatchState(
            paired = paired,
            link = if (paired) Link.WAITING else Link.NONE,
            hello = s?.hello,
            items = s?.items.orEmpty(),
            syncedAt = s?.at ?: 0,
            calls = store.calls,
            reply = store.reply,
            notes = store.notes,
            noteApps = store.noteApps,
        )
        store.look?.let { Ink.wear(it) }
        scope.launch {
            library.load()
            combine(now.map { it.theme?.id }.distinctUntilChanged(), library.packages) { id, all ->
                if (id == null) Look.OWN else all.firstOrNull { it.kind == Kind.THEME && it.id == id }?.look
            }.collect { if (it != null) wear(it) }
        }
        WatchService.start(context)
    }

    private fun WatchState.unpaired() = WatchState(calls = calls, reply = reply, notes = notes, noteApps = noteApps)

    private fun wear(look: Look) {
        store.look = look
        Ink.wear(look)
    }

    fun update(f: (WatchState) -> WatchState) = now.update(f)

    fun learned(hello: Hello, items: List<Installed>) {
        val at = System.currentTimeMillis()
        store.snapshot = Snapshot(hello, items, at)
        update { it.copy(hello = hello, items = items, syncedAt = at) }
    }

    fun styleOf(id: String) = looks.value[id] ?: Style()

    fun setStyle(id: String, style: Style) {
        keep(id, style)
        unsent(waiting.value + id)
        session?.stylesChanged()
    }

    fun styleLearned(id: String, style: Style) {
        if (id !in waiting.value && style != styleOf(id)) keep(id, style)
    }

    fun styleSent(id: String, style: Style) {
        if (style == styleOf(id)) unsent(waiting.value - id)
    }

    private fun keep(id: String, style: Style) {
        store.putStyle(id, style)
        looks.update { if (style.plain) it - id else it + (id to style) }
    }

    private fun unsent(ids: Set<String>) {
        store.unsent = ids
        waiting.value = ids
    }

    fun paired(address: String) {
        unsent(waiting.value + looks.value.keys)
        store.address = address
        store.snapshot = null
        update { it.unpaired().copy(paired = true, link = Link.WAITING) }
        WatchService.restart(context)
    }

    fun forget() {
        store.address?.let { Companion(context).leave(it) }
        store.address = null
        store.snapshot = null
        update { it.unpaired() }
        WatchService.stop(context)
    }

    fun reconnect() = WatchService.restart(context)

    fun setCalls(c: CallSettings) {
        store.calls = c
        update { it.copy(calls = c) }
        session?.callsChanged()
    }

    fun setCover(c: Cover) {
        session?.coverWanted(c)
    }

    fun setReply(words: String?) {
        store.reply = words
        update { it.copy(reply = words) }
    }

    fun setNotes(n: NoteSettings) {
        store.notes = n
        update { it.copy(notes = n) }
        session?.notesChanged()
    }

    fun appsSeen(apps: Map<String, String>) {
        val before = state.value.noteApps
        val all = before + apps
        if (all == before) return
        store.noteApps = all
        update { it.copy(noteApps = all) }
    }

    fun install(p: Package) {
        if (state.value.transfer?.going == true) return
        if (p.kind == Kind.FACE && p.id in looks.value) unsent(waiting.value + p.id)
        update { it.copy(transfer = Transfer(p, Phase.WAITING)) }
        session?.transferWanted()
    }

    fun retry() {
        val t = state.value.transfer ?: return
        if (!t.going) install(t.pack)
    }

    fun closeTransfer() {
        val going = state.value.transfer?.going == true
        update { it.copy(transfer = null) }
        if (going) session?.cancelTransfer()
    }

    fun use(id: String) = command(id) { it.use(id) }

    fun remove(id: String) {
        val themes = state.value.of(Kind.THEME)
        val theme = themes.firstOrNull { it.id == id }
        val next = themes.firstOrNull { it.id != id && it.error.isEmpty() }
        if (theme != null && next == null) return
        command(id) {
            if (theme?.shown == true && next != null) it.use(next.id)
            it.remove(id)
        }
    }

    fun delete(p: Package) {
        scope.launch { library.forget(p) }
    }

    fun restoreBundled() {
        scope.launch { library.restore() }
    }

    fun sync() = command("") { it.syncAll() }

    fun troubleSeen() = update { it.copy(trouble = null) }

    private fun command(id: String, what: suspend (Session) -> Unit) {
        val s = session ?: return update { it.copy(trouble = Trouble.Lost) }
        if (state.value.busy != null) return
        update { it.copy(busy = id, trouble = null) }
        scope.launch {
            val trouble = troubleOf { what(s) }
            update { it.copy(busy = null, trouble = trouble) }
        }
    }

    suspend fun troubleOf(what: suspend () -> Unit): Trouble? = try {
        what()
        null
    } catch (e: WatchRefused) {
        Trouble.Refused(e.status, e.reason)
    } catch (_: LinkLost) {
        Trouble.Lost
    }
}
