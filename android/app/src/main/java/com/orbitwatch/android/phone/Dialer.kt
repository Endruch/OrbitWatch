package com.orbitwatch.android.phone

import android.Manifest.permission.CALL_PHONE
import android.content.Context
import android.content.pm.PackageManager.PERMISSION_GRANTED
import android.media.AudioManager
import android.net.Uri
import android.os.Bundle
import android.telecom.TelecomManager
import android.telephony.TelephonyManager
import android.util.Log
import com.orbitwatch.android.Hub
import com.orbitwatch.android.protocol.DialRequest
import com.orbitwatch.android.protocol.DialResult

class Dialer(private val context: Context) {
    companion object {
        fun allowed(c: Context) = c.checkSelfPermission(CALL_PHONE) == PERMISSION_GRANTED
    }

    var known: Set<String> = emptySet()
    private val answered = object : LinkedHashMap<Long, DialResult>() {
        override fun removeEldestEntry(e: MutableMap.MutableEntry<Long, DialResult>) = size > 64
    }

    fun answer(r: DialRequest): DialResult = answered.getOrPut(r.id) { dial(r.id, r.number) }

    private fun dial(id: Long, number: String): DialResult {
        if (!Hub.store.calls.dial) return DialResult.OFF
        if (!allowed(context)) return DialResult.NO_PERMISSION
        if (number !in known) return DialResult.UNKNOWN
        val mode = context.getSystemService(AudioManager::class.java).mode
        if (mode != AudioManager.MODE_NORMAL) return DialResult.BUSY
        return try {
            if (context.getSystemService(TelephonyManager::class.java).isEmergencyNumber(number)) return DialResult.FAILED
            Talks.placing(id, number)
            context.getSystemService(TelecomManager::class.java).placeCall(Uri.fromParts("tel", number, null), Bundle())
            DialResult.STARTED
        } catch (e: SecurityException) {
            Talks.failed()
            Log.w("OrbitWatch", "the call was refused", e)
            DialResult.NO_PERMISSION
        } catch (e: RuntimeException) {
            Talks.failed()
            Log.w("OrbitWatch", "the call did not start", e)
            DialResult.FAILED
        }
    }
}
