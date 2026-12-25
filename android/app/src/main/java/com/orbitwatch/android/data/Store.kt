package com.orbitwatch.android.data

import android.content.Context
import androidx.core.content.edit
import com.orbitwatch.android.protocol.Hello
import com.orbitwatch.android.protocol.Installed
import com.orbitwatch.android.protocol.Style
import com.orbitwatch.android.protocol.WatchTheme
import org.json.JSONArray
import org.json.JSONException
import org.json.JSONObject
import java.util.Base64

data class CallSettings(val log: Boolean = false, val names: Boolean = false, val dial: Boolean = false)

data class Snapshot(val hello: Hello, val items: List<Installed>, val at: Long)

private const val STYLE = "style:"

class Store(context: Context) {
    private val p = context.getSharedPreferences("orbit", Context.MODE_PRIVATE)

    var address: String?
        get() = p.getString("address", null)
        set(v) = p.edit { putString("address", v) }

    var calls: CallSettings
        get() = CallSettings(p.getBoolean("calls_log", false), p.getBoolean("calls_names", false), p.getBoolean("calls_dial", false))
        set(v) = p.edit { putBoolean("calls_log", v.log).putBoolean("calls_names", v.names).putBoolean("calls_dial", v.dial) }

    val styles: Map<String, Style>
        get() = p.all.entries.mapNotNull { (k, v) ->
            if (!k.startsWith(STYLE) || v !is String) return@mapNotNull null
            Style.read(Base64.getDecoder().decode(v))?.let { k.removePrefix(STYLE) to it }
        }.toMap()

    fun putStyle(id: String, style: Style) = p.edit {
        if (style.plain) remove(STYLE + id) else putString(STYLE + id, Base64.getEncoder().encodeToString(style.packed()))
    }

    var unsent: Set<String>
        get() = p.getStringSet("styles_unsent", null).orEmpty().toSet()
        set(v) = p.edit { putStringSet("styles_unsent", v) }

    var snapshot: Snapshot?
        get() = try {
            p.getString("snapshot", null)?.let { read(JSONObject(it)) }
        } catch (_: JSONException) {
            null
        }
        set(v) = p.edit { putString("snapshot", v?.let { write(it).toString() }) }

    var phoneTheme: Choice
        get() = choice(p.getString("theme", null)) ?: Choice(THEMES[0].id)
        set(v) = p.edit { putString("theme", write(v).toString()) }

    var themeEdits: Map<String, Choice>
        get() = THEMES.mapNotNull { t -> choice(p.getString("theme_${t.id}", null))?.let { t.id to it } }.toMap()
        set(v) = p.edit { THEMES.forEach { t -> putString("theme_${t.id}", v[t.id]?.let { write(it).toString() }) } }

    var before: Before?
        get() = try {
            p.getString("theme_before", null)?.let { text ->
                val o = JSONObject(text)
                val colors = o.optJSONArray("colors")
                Before(
                    if (o.has("phone")) choice(o.getString("phone")) else null,
                    colors?.let { c -> WatchTheme(o.getString("watch"), List(c.length()) { c.getInt(it) }) },
                    o.optString("face").ifEmpty { null },
                )
            }
        } catch (_: JSONException) {
            null
        }
        set(v) = p.edit {
            putString("theme_before", v?.let { b ->
                JSONObject().apply {
                    b.phone?.let { put("phone", write(it).toString()) }
                    b.watch?.let { put("watch", it.id).put("colors", JSONArray(it.colors)) }
                    b.face?.let { put("face", it) }
                }.toString()
            })
        }

    private fun write(c: Choice) = JSONObject().put("id", c.id).putOpt("accent", c.accent).putOpt("second", c.second)

    private fun choice(s: String?): Choice? = try {
        s?.let { JSONObject(it) }?.let { o ->
            Choice(o.getString("id"), if (o.has("accent")) o.getInt("accent") else null, if (o.has("second")) o.getInt("second") else null)
        }?.takeIf { c -> THEMES.any { it.id == c.id } }
    } catch (_: JSONException) {
        null
    }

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
