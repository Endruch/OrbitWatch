package com.orbitwatch.android.phone

import android.Manifest.permission.ANSWER_PHONE_CALLS
import android.Manifest.permission.READ_CALL_LOG
import android.Manifest.permission.READ_PHONE_STATE
import android.Manifest.permission.SEND_SMS
import android.app.Activity
import android.app.NotificationManager
import android.app.PendingIntent
import android.content.BroadcastReceiver
import android.content.Context
import android.content.Intent
import android.content.IntentFilter
import android.content.pm.PackageManager.PERMISSION_GRANTED
import android.net.Uri
import android.os.PowerManager
import android.telecom.TelecomManager
import android.telephony.SmsManager
import android.telephony.SubscriptionManager
import android.telephony.TelephonyManager
import android.util.Log
import com.orbitwatch.android.Hub
import com.orbitwatch.android.protocol.RejectRequest
import com.orbitwatch.android.protocol.RejectResult
import com.orbitwatch.android.protocol.RingDo
import com.orbitwatch.android.protocol.RingRequest
import kotlinx.coroutines.channels.Channel
import kotlinx.coroutines.withTimeoutOrNull
import kotlin.random.Random

data class Ringing(val id: Int, val line: Int, val number: String, val quiet: Boolean)

class Ringer(private val context: Context) : BroadcastReceiver() {
    companion object {
        private const val TAG = "OrbitWatch"
        private const val SENT = "com.orbitwatch.android.SENT"
        private const val SENT_WAIT = 60_000L
        val NEEDED = listOf(READ_PHONE_STATE, ANSWER_PHONE_CALLS, READ_CALL_LOG)

        fun allowed(c: Context) = NEEDED.all { c.checkSelfPermission(it) == PERMISSION_GRANTED }

        fun mayText(c: Context) = c.checkSelfPermission(SEND_SMS) == PERMISSION_GRANTED
    }

    @Volatile var now: Ringing? = null
        private set
    private val answered = object : LinkedHashMap<Long, RejectResult>() {
        override fun removeEldestEntry(e: MutableMap.MutableEntry<Long, RejectResult>) = size > 64
    }

    fun listen() {
        context.registerReceiver(this, IntentFilter(TelephonyManager.ACTION_PHONE_STATE_CHANGED))
    }

    fun close() = context.unregisterReceiver(this)

    override fun onReceive(c: Context, i: Intent) {
        if (i.action != TelephonyManager.ACTION_PHONE_STATE_CHANGED) return
        Talks.phoneChanged(context, i.getStringExtra(TelephonyManager.EXTRA_STATE) == TelephonyManager.EXTRA_STATE_OFFHOOK)
        val line = i.getIntExtra(SubscriptionManager.EXTRA_SUBSCRIPTION_INDEX, SubscriptionManager.INVALID_SUBSCRIPTION_ID)
        val before = now
        now = if (i.getStringExtra(TelephonyManager.EXTRA_STATE) == TelephonyManager.EXTRA_STATE_RINGING) {
            @Suppress("DEPRECATION")
            val number = i.getStringExtra(TelephonyManager.EXTRA_INCOMING_NUMBER)
            if (before != null && before.line == line) before.copy(number = number ?: before.number)
            else Ringing(Random.nextInt(1, Int.MAX_VALUE), line, number.orEmpty(), quiet(number.orEmpty()))
        } else if (before != null && before.line != line && SubscriptionManager.isValidSubscriptionId(line)) before else null
        if (now != null && now?.id != before?.id) full = !context.getSystemService(PowerManager::class.java).isInteractive
        now?.let { Talks.ringing(it) }
        if (hushed && now?.id != before?.id) {
            hushed = false
            Notes.silence(false)
        }
        if (now != before) Hub.session?.ringChanged()
    }

    private fun quiet(number: String): Boolean {
        val n = context.getSystemService(NotificationManager::class.java)
        if (n.currentInterruptionFilter == NotificationManager.INTERRUPTION_FILTER_ALL) return false
        return try {
            !n.matchesCallFilter(Uri.fromParts("tel", number, null))
        } catch (_: SecurityException) {
            true
        }
    }

    private var hushed = false
    private var full = false

    fun act(r: RingRequest): RejectResult = answered.getOrPut(r.id) { if (r.what == RingDo.ANSWER) answer(r.call) else silence(r.call) }

    private fun answer(call: Int): RejectResult {
        val c = now?.takeIf { it.id == call } ?: return RejectResult.GONE
        return Talks.answer(context, c)
    }

    private fun silence(call: Int): RejectResult {
        if (now?.id != call) return RejectResult.GONE
        hushed = Notes.silence(true, full)
        return if (hushed) RejectResult.DONE else RejectResult.NO_PERMISSION
    }

    fun reject(r: RejectRequest): RejectResult = answered.getOrPut(r.id) { end(r.call) }

    private fun end(call: Int): RejectResult {
        val c = now?.takeIf { it.id == call } ?: return RejectResult.GONE
        if (!allowed(context)) return RejectResult.NO_PERMISSION
        return try {
            val phone = context.getSystemService(TelephonyManager::class.java)
                .let { if (SubscriptionManager.isValidSubscriptionId(c.line)) it.createForSubscriptionId(c.line) else it }
            if (phone.callStateForSubscription != TelephonyManager.CALL_STATE_RINGING) return RejectResult.GONE
            @Suppress("DEPRECATION")
            if (context.getSystemService(TelecomManager::class.java).endCall()) RejectResult.DONE else RejectResult.FAILED
        } catch (e: SecurityException) {
            Log.w(TAG, "the rejection was refused", e)
            RejectResult.NO_PERMISSION
        } catch (e: RuntimeException) {
            Log.w(TAG, "the call was not rejected", e)
            RejectResult.FAILED
        }
    }

    suspend fun text(call: Ringing, words: String): Boolean {
        if (call.number.isEmpty() || !mayText(context)) return false
        val action = "$SENT.${call.id}"
        val results = Channel<Boolean>(Channel.UNLIMITED)
        val receiver = object : BroadcastReceiver() {
            override fun onReceive(c: Context, i: Intent) {
                if (resultCode != Activity.RESULT_OK) Log.w(TAG, "the message was not sent: $resultCode")
                results.trySend(resultCode == Activity.RESULT_OK)
            }
        }
        context.registerReceiver(receiver, IntentFilter(action), Context.RECEIVER_NOT_EXPORTED)
        return try {
            val sms = context.getSystemService(SmsManager::class.java)
                .let { if (SubscriptionManager.isValidSubscriptionId(call.line)) it.createForSubscriptionId(call.line) else it }
            val parts = sms.divideMessage(words)
            val sent = parts.indices.map {
                PendingIntent.getBroadcast(context, it, Intent(action).setPackage(context.packageName), PendingIntent.FLAG_ONE_SHOT or PendingIntent.FLAG_IMMUTABLE)
            }
            sms.sendMultipartTextMessage(call.number, null, parts, ArrayList(sent), null)
            withTimeoutOrNull(SENT_WAIT) { parts.all { results.receive() } } ?: false
        } catch (e: SecurityException) {
            Log.w(TAG, "the message was refused", e)
            false
        } catch (e: RuntimeException) {
            Log.w(TAG, "the message was not sent", e)
            false
        } finally {
            context.unregisterReceiver(receiver)
        }
    }
}
