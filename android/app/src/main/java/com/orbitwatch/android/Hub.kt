package com.orbitwatch.android

import android.annotation.SuppressLint
import android.content.Context
import com.orbitwatch.android.data.Before
import com.orbitwatch.android.data.CallSettings
import com.orbitwatch.android.data.Choice
import com.orbitwatch.android.data.Library
import com.orbitwatch.android.data.Package
import com.orbitwatch.android.data.Snapshot
import com.orbitwatch.android.data.Store
import com.orbitwatch.android.data.THEMES
import com.orbitwatch.android.link.Session
import com.orbitwatch.android.link.WatchService
import com.orbitwatch.android.protocol.Hello
import com.orbitwatch.android.protocol.Installed
import com.orbitwatch.android.protocol.LinkLost
import com.orbitwatch.android.protocol.Style
import com.orbitwatch.android.protocol.WatchRefused
import com.orbitwatch.android.protocol.WatchTheme
import com.orbitwatch.android.ui.Ink
import kotlinx.coroutines.CoroutineScope
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.SupervisorJob
import kotlinx.coroutines.flow.MutableStateFlow
import kotlinx.coroutines.flow.StateFlow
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
    val transfer: Transfer? = null,
    val busy: String? = null,
    val trouble: Trouble? = null,
    val theme: WatchTheme? = null,
    val phoneTheme: Choice = Choice(THEMES[0].id),
    val themeEdits: Map<String, Choice> = emptyMap(),
    val before: Before? = null,
) {
    val ready get() = link == Link.READY
    val face get() = items.firstOrNull { it.shown && !it.app }
    val faces get() = items.filter { !it.app }
    val apps get() = items.filter { it.app }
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
        library = Library(context)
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
            phoneTheme = store.phoneTheme,
            themeEdits = store.themeEdits,
            before = store.before,
        )
        Ink.wear(store.phoneTheme.look)
        scope.launch { library.load() }
        WatchService.start(context)
    }

    private fun WatchState.unpaired() = WatchState(calls = calls, phoneTheme = phoneTheme, themeEdits = themeEdits)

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

    fun install(p: Package) {
        if (state.value.transfer?.going == true) return
        if (!p.app && p.id in looks.value) unsent(waiting.value + p.id)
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

    fun remove(id: String) = command(id) { it.remove(id) }

    fun editTheme(c: Choice) {
        val edits = if (c == Choice(c.id)) state.value.themeEdits - c.id else state.value.themeEdits + (c.id to c)
        store.themeEdits = edits
        update { it.copy(themeEdits = edits) }
    }

    fun applyTheme(c: Choice, watch: Boolean, phone: Boolean, face: Package?) {
        val s = state.value
        if (s.busy != null || s.transfer?.going == true) return
        val before = Before(if (phone) s.phoneTheme else null, if (watch) s.theme else null, if (face != null) s.face?.id else null)
        val finish = {
            if (phone) wear(c)
            remember(before)
        }
        if (!watch && face == null) return finish()
        command(c.id) { session ->
            if (watch) session.setTheme(WatchTheme(c.id, c.look.forWatch))
            finish()
            if (face == null) return@command
            if (state.value.items.any { face.same(it) }) session.use(face.id) else install(face)
        }
    }

    fun themeBack() {
        val s = state.value
        val b = s.before ?: return
        val finish = {
            b.phone?.let { wear(it) }
            remember(null)
        }
        if (b.watch == null && b.face == null) return finish()
        command("") { session ->
            b.watch?.let { session.setTheme(it) }
            b.face?.takeIf { f -> state.value.faces.any { it.id == f } }?.let { session.use(it) }
            finish()
        }
    }

    private fun wear(c: Choice) {
        store.phoneTheme = c
        update { it.copy(phoneTheme = c) }
        Ink.wear(c.look)
    }

    private fun remember(b: Before?) {
        store.before = b
        update { it.copy(before = b) }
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
