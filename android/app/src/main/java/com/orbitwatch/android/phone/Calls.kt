package com.orbitwatch.android.phone

import android.Manifest.permission.READ_CALL_LOG
import android.Manifest.permission.READ_CONTACTS
import android.content.ContentResolver
import android.content.Context
import android.content.pm.PackageManager.PERMISSION_GRANTED
import android.net.Uri
import android.os.Bundle
import android.provider.CallLog
import android.provider.ContactsContract
import com.orbitwatch.android.protocol.CallEntry
import com.orbitwatch.android.protocol.CallKind
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.withContext
import java.util.TimeZone

object Calls {
    fun allowed(c: Context) = c.checkSelfPermission(READ_CALL_LOG) == PERMISSION_GRANTED

    fun namesAllowed(c: Context) = c.checkSelfPermission(READ_CONTACTS) == PERMISSION_GRANTED

    suspend fun read(c: Context, most: Int, names: Boolean): List<CallEntry> = withContext(Dispatchers.IO) {
        val out = mutableListOf<CallEntry>()
        val known = HashMap<String, String>()
        val columns = arrayOf(CallLog.Calls.TYPE, CallLog.Calls.DATE, CallLog.Calls.NUMBER, CallLog.Calls.NUMBER_PRESENTATION, CallLog.Calls.CACHED_NAME)
        val order = Bundle().apply {
            putStringArray(ContentResolver.QUERY_ARG_SORT_COLUMNS, arrayOf(CallLog.Calls.DATE))
            putInt(ContentResolver.QUERY_ARG_SORT_DIRECTION, ContentResolver.QUERY_SORT_DIRECTION_DESCENDING)
        }
        c.contentResolver.query(CallLog.Calls.CONTENT_URI, columns, order, null)?.use { q ->
            while (out.size < most && q.moveToNext()) {
                val kind = kind(q.getInt(0)) ?: continue
                val at = q.getLong(1)
                val number = if (q.getInt(3) == CallLog.Calls.PRESENTATION_ALLOWED) q.getString(2).orEmpty() else ""
                val name = when {
                    !names || number.isEmpty() -> ""
                    else -> known.getOrPut(number) { contact(c, number) ?: q.getString(4).orEmpty() }
                }
                out += CallEntry(kind, (at + TimeZone.getDefault().getOffset(at)) / 1000, number, name)
            }
        }
        out
    }

    private fun kind(type: Int) = when (type) {
        CallLog.Calls.INCOMING_TYPE, CallLog.Calls.ANSWERED_EXTERNALLY_TYPE -> CallKind.INCOMING
        CallLog.Calls.OUTGOING_TYPE -> CallKind.OUTGOING
        CallLog.Calls.MISSED_TYPE, CallLog.Calls.VOICEMAIL_TYPE -> CallKind.MISSED
        CallLog.Calls.REJECTED_TYPE, CallLog.Calls.BLOCKED_TYPE -> CallKind.REJECTED
        else -> null
    }

    private fun contact(c: Context, number: String): String? {
        if (!namesAllowed(c)) return null
        val uri = Uri.withAppendedPath(ContactsContract.PhoneLookup.CONTENT_FILTER_URI, Uri.encode(number))
        return c.contentResolver.query(uri, arrayOf(ContactsContract.PhoneLookup.DISPLAY_NAME), null, null, null)?.use {
            if (it.moveToFirst()) it.getString(0) else null
        }
    }
}
