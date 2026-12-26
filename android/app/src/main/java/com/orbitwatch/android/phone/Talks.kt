package com.orbitwatch.android.phone

import android.Manifest.permission.ANSWER_PHONE_CALLS
import android.Manifest.permission.CALL_PHONE
import android.Manifest.permission.READ_PHONE_STATE
import android.content.Context
import android.content.pm.PackageManager.PERMISSION_GRANTED
import android.os.SystemClock
import android.telecom.Call
import android.telecom.InCallService
import android.telecom.TelecomManager
import android.telephony.TelephonyManager
import android.util.Log
import com.orbitwatch.android.Hub
import com.orbitwatch.android.protocol.HangupRequest
import com.orbitwatch.android.protocol.RejectResult
import com.orbitwatch.android.protocol.TalkState

data class Talking(val id: Int, val number: String, val state: TalkState, val since: Long)

object Talks {
    private const val TAG = "OrbitWatch"
    private const val START_WAIT = 30_000L
    val NEEDED = listOf(CALL_PHONE, READ_PHONE_STATE, ANSWER_PHONE_CALLS)

    private data class Placed(val id: Int, val number: String, val at: Long)

    fun allowed(c: Context) = NEEDED.all { c.checkSelfPermission(it) == PERMISSION_GRANTED }

    @Volatile var now: Talking? = null
        private set
    private var placed: Placed? = null
    private var call: Call? = null
    private val answered = object : LinkedHashMap<Long, RejectResult>() {
        override fun removeEldestEntry(e: MutableMap.MutableEntry<Long, RejectResult>) = size > 64
    }
    private val changes = object : Call.Callback() {
        override fun onStateChanged(c: Call, state: Int) = follow(c)

        override fun onDetailsChanged(c: Call, details: Call.Details) = follow(c)
    }

    private fun set(t: Talking?) {
        if (t == now) return
        if (t?.state != now?.state) Log.i(TAG, "the watch's call: ${t?.state ?: TalkState.OVER}")
        now = t
        Hub.session?.talkChanged()
    }

    @Synchronized
    fun placing(id: Long, number: String) {
        call?.unregisterCallback(changes)
        call = null
        set(null)
        placed = Placed(id.toInt(), number, SystemClock.elapsedRealtime())
    }

    @Synchronized
    fun failed() {
        placed = null
    }

    @Synchronized
    fun added(c: Call) {
        val p = placed ?: return
        if (call != null || SystemClock.elapsedRealtime() - p.at > START_WAIT || c.details.callDirection != Call.Details.DIRECTION_OUTGOING) return
        call = c
        c.registerCallback(changes)
        follow(c)
    }

    @Synchronized
    private fun follow(c: Call) {
        val p = placed ?: return
        if (c !== call) return
        when (c.details.state) {
            Call.STATE_DISCONNECTED -> removed(c)
            Call.STATE_ACTIVE, Call.STATE_HOLDING -> set(Talking(p.id, p.number, TalkState.TALKING, c.details.connectTimeMillis))
            Call.STATE_DISCONNECTING -> Unit
            else -> set(Talking(p.id, p.number, TalkState.DIALING, 0))
        }
    }

    @Synchronized
    fun removed(c: Call) {
        if (c !== call) return
        c.unregisterCallback(changes)
        call = null
        placed = null
        set(null)
    }

    @Synchronized
    fun phoneChanged(c: Context) {
        val p = placed ?: return
        if (call != null || c.checkSelfPermission(READ_PHONE_STATE) != PERMISSION_GRANTED) return
        val busy = c.getSystemService(TelecomManager::class.java).isInCall
        when {
            busy && (now != null || SystemClock.elapsedRealtime() - p.at < START_WAIT) -> set(Talking(p.id, p.number, TalkState.UNKNOWN, 0))
            !busy && now != null -> {
                placed = null
                set(null)
            }
        }
    }

    @Synchronized
    fun hangUp(c: Context, r: HangupRequest): RejectResult = answered.getOrPut(r.id) { end(c, r.call) }

    private fun end(c: Context, id: Int): RejectResult {
        if (now?.id != id) return RejectResult.GONE
        return try {
            call?.let {
                it.disconnect()
                return RejectResult.DONE
            }
            if (c.checkSelfPermission(ANSWER_PHONE_CALLS) != PERMISSION_GRANTED) return RejectResult.NO_PERMISSION
            @Suppress("DEPRECATION")
            if (c.getSystemService(TelephonyManager::class.java).callState == TelephonyManager.CALL_STATE_RINGING) return RejectResult.FAILED
            @Suppress("DEPRECATION")
            if (c.getSystemService(TelecomManager::class.java).endCall()) RejectResult.DONE else RejectResult.FAILED
        } catch (e: SecurityException) {
            Log.w(TAG, "hanging up was refused", e)
            RejectResult.NO_PERMISSION
        } catch (e: RuntimeException) {
            Log.w(TAG, "the call was not ended", e)
            RejectResult.FAILED
        }
    }
}

class TalkService : InCallService() {
    override fun onCallAdded(c: Call) = Talks.added(c)

    override fun onCallRemoved(c: Call) = Talks.removed(c)
}
