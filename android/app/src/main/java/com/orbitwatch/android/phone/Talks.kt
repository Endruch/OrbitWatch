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
import android.telecom.VideoProfile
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

    private data class Subject(val id: Int, val number: String, val at: Long, val incoming: Boolean)

    fun allowed(c: Context) = NEEDED.all { c.checkSelfPermission(it) == PERMISSION_GRANTED }

    @Volatile var now: Talking? = null
        private set
    private var subject: Subject? = null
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
        subject = Subject(id.toInt(), number, SystemClock.elapsedRealtime(), false)
    }

    @Synchronized
    fun ringing(r: Ringing) {
        if (now != null) return
        subject = Subject(r.id, r.number, SystemClock.elapsedRealtime(), true)
        call?.let { follow(it) }
    }

    @Synchronized
    fun failed() {
        subject = null
    }

    @Synchronized
    fun added(c: Call) {
        if (call != null) return
        if (c.details.callDirection != Call.Details.DIRECTION_INCOMING) {
            val p = subject ?: return
            if (p.incoming || SystemClock.elapsedRealtime() - p.at > START_WAIT) return
        }
        call = c
        c.registerCallback(changes)
        follow(c)
    }

    @Synchronized
    private fun follow(c: Call) {
        if (c !== call) return
        if (c.details.state == Call.STATE_DISCONNECTED) return removed(c)
        val p = subject ?: return
        when (c.details.state) {
            Call.STATE_ACTIVE, Call.STATE_HOLDING -> set(Talking(p.id, p.number, TalkState.TALKING, c.details.connectTimeMillis))
            Call.STATE_DISCONNECTING, Call.STATE_RINGING -> Unit
            else -> if (!p.incoming) set(Talking(p.id, p.number, TalkState.DIALING, 0))
        }
    }

    @Synchronized
    fun removed(c: Call) {
        if (c !== call) return
        c.unregisterCallback(changes)
        call = null
        subject = null
        set(null)
    }

    @Synchronized
    fun phoneChanged(c: Context, offhook: Boolean) {
        val p = subject ?: return
        if (call != null || c.checkSelfPermission(READ_PHONE_STATE) != PERMISSION_GRANTED) return
        val busy = c.getSystemService(TelecomManager::class.java).isInCall && (offhook || !p.incoming)
        when {
            busy && (now != null || p.incoming || SystemClock.elapsedRealtime() - p.at < START_WAIT) -> set(Talking(p.id, p.number, TalkState.UNKNOWN, 0))
            !busy && (now != null || (p.incoming && !c.getSystemService(TelecomManager::class.java).isInCall)) -> {
                subject = null
                set(null)
            }
        }
    }

    @Synchronized
    fun answer(c: Context, r: Ringing): RejectResult = try {
        val own = call?.takeIf { it.details.state == Call.STATE_RINGING && subject?.id == r.id }
        if (own != null) {
            own.answer(VideoProfile.STATE_AUDIO_ONLY)
            RejectResult.DONE
        } else if (c.checkSelfPermission(ANSWER_PHONE_CALLS) != PERMISSION_GRANTED) RejectResult.NO_PERMISSION
        else {
            @Suppress("DEPRECATION")
            c.getSystemService(TelecomManager::class.java).acceptRingingCall()
            RejectResult.DONE
        }
    } catch (e: SecurityException) {
        Log.w(TAG, "answering was refused", e)
        RejectResult.NO_PERMISSION
    } catch (e: RuntimeException) {
        Log.w(TAG, "the call was not answered", e)
        RejectResult.FAILED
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
