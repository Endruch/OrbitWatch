package com.orbitwatch.android

import android.annotation.SuppressLint
import android.content.Context
import com.orbitwatch.android.data.CallSettings
import com.orbitwatch.android.data.Library
import com.orbitwatch.android.data.Package
import com.orbitwatch.android.data.Snapshot
import com.orbitwatch.android.data.Store
import com.orbitwatch.android.link.Session
import com.orbitwatch.android.link.WatchService
import com.orbitwatch.android.protocol.Hello
import com.orbitwatch.android.protocol.Installed
import com.orbitwatch.android.protocol.LinkLost
import com.orbitwatch.android.protocol.WatchRefused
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

    fun begin(c: Context) {
        context = c.applicationContext
        store = Store(context)
        library = Library(context)
        val s = store.snapshot
        val paired = store.address != null
        now.value = WatchState(
            paired = paired,
            link = if (paired) Link.WAITING else Link.NONE,
            hello = s?.hello,
            items = s?.items.orEmpty(),
            syncedAt = s?.at ?: 0,
            calls = store.calls,
        )
        scope.launch { library.load() }
        WatchService.start(context)
    }

    fun update(f: (WatchState) -> WatchState) = now.update(f)

    fun learned(hello: Hello, items: List<Installed>) {
        val at = System.currentTimeMillis()
        store.snapshot = Snapshot(hello, items, at)
        update { it.copy(hello = hello, items = items, syncedAt = at) }
    }

    fun paired(address: String) {
        store.address = address
        store.snapshot = null
        update { WatchState(paired = true, link = Link.WAITING, calls = it.calls) }
        WatchService.restart(context)
    }

    fun forget() {
        store.address = null
        store.snapshot = null
        update { WatchState(calls = it.calls) }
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
