package com.orbitwatch.android.data

import android.content.Context
import androidx.core.content.edit
import com.orbitwatch.android.protocol.Hello
import com.orbitwatch.android.protocol.Installed
import org.json.JSONArray
import org.json.JSONException
import org.json.JSONObject

data class CallSettings(val log: Boolean = false, val names: Boolean = false, val dial: Boolean = false)

data class Snapshot(val hello: Hello, val items: List<Installed>, val at: Long)

class Store(context: Context) {
    private val p = context.getSharedPreferences("orbit", Context.MODE_PRIVATE)

    var address: String?
        get() = p.getString("address", null)
        set(v) = p.edit { putString("address", v) }

    var calls: CallSettings
        get() = CallSettings(p.getBoolean("calls_log", false), p.getBoolean("calls_names", false), p.getBoolean("calls_dial", false))
        set(v) = p.edit { putBoolean("calls_log", v.log).putBoolean("calls_names", v.names).putBoolean("calls_dial", v.dial) }

    var snapshot: Snapshot?
        get() = try {
            p.getString("snapshot", null)?.let { read(JSONObject(it)) }
        } catch (_: JSONException) {
            null
        }
        set(v) = p.edit { putString("snapshot", v?.let { write(it).toString() }) }

    private fun write(s: Snapshot) = JSONObject().apply {
        put("at", s.at)
        with(s.hello) {
            put("hello", JSONArray(listOf(protocol, engine, flags, frame, window, total, free, packageMost, faces, facesMost, firmware, apps, appsMost)))
        }
        put("items", JSONArray(s.items.map { JSONArray(listOf(it.id, it.name, it.version, it.size, it.app, it.shown, it.error)) }))
    }

    private fun read(o: JSONObject): Snapshot {
        val h = o.getJSONArray("hello")
        val hello = Hello(
            h.getInt(0), h.getInt(1), h.getInt(2), h.getInt(3), h.getInt(4), h.getLong(5), h.getLong(6), h.getLong(7),
            h.getInt(8), h.getInt(9), h.getString(10), h.getInt(11), h.getInt(12),
        )
        val l = o.getJSONArray("items")
        val items = List(l.length()) {
            val i = l.getJSONArray(it)
            Installed(i.getString(0), i.getString(1), i.getLong(2), i.getLong(3), i.getBoolean(4), i.getBoolean(5), i.getString(6))
        }
        return Snapshot(hello, items, o.getLong("at"))
    }
}
