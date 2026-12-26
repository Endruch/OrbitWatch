package com.orbitwatch.android.data

import android.content.Context
import androidx.core.content.edit
import com.orbitwatch.android.protocol.Hello
import com.orbitwatch.android.protocol.Installed
import com.orbitwatch.android.protocol.Kind
import com.orbitwatch.android.protocol.Style
import org.json.JSONArray
import org.json.JSONException
import org.json.JSONObject
import java.util.Base64

data class CallSettings(val log: Boolean = false, val names: Boolean = false, val dial: Boolean = false)

data class NoteSettings(val on: Boolean = false, val ongoing: Boolean = false, val muted: Set<String> = emptySet(), val phrases: List<String>? = null, val still: Boolean = false, val stillBuzz: Boolean = false)

data class Snapshot(val hello: Hello, val items: List<Installed>, val at: Long)

private const val STYLE = "style:"

class Store(context: Context) {
    private val p = context.getSharedPreferences("orbit", Context.MODE_PRIVATE)

    var address: String?
        get() = p.getString("address", null)
        set(v) = p.edit { putString("address", v) }

    var parted: Boolean
        get() = p.getBoolean("parted", false)
        set(v) = p.edit { putBoolean("parted", v) }

    var calls: CallSettings
        get() = CallSettings(p.getBoolean("calls_log", false), p.getBoolean("calls_names", false), p.getBoolean("calls_dial", false))
        set(v) = p.edit { putBoolean("calls_log", v.log).putBoolean("calls_names", v.names).putBoolean("calls_dial", v.dial) }

    var reply: String?
        get() = p.getString("calls_reply", null)
        set(v) = p.edit { putString("calls_reply", v) }

    var notes: NoteSettings
        get() = NoteSettings(
            p.getBoolean("notes_on", false), p.getBoolean("notes_ongoing", false), p.getStringSet("notes_muted", null).orEmpty().toSet(),
            p.getString("notes_phrases", null)?.let { s -> JSONArray(s).let { a -> List(a.length()) { a.getString(it) } } },
            p.getBoolean("notes_still", false), p.getBoolean("notes_still_buzz", false),
        )
        set(v) = p.edit {
            putBoolean("notes_on", v.on).putBoolean("notes_ongoing", v.ongoing).putStringSet("notes_muted", v.muted)
            putBoolean("notes_still", v.still).putBoolean("notes_still_buzz", v.stillBuzz)
            putString("notes_phrases", v.phrases?.let { JSONArray(it).toString() })
        }

    var noteApps: Map<String, String>
        get() = p.getString("notes_apps", null)?.let { s -> JSONObject(s).let { o -> o.keys().asSequence().associateWith { o.getString(it) } } }.orEmpty()
        set(v) = p.edit { putString("notes_apps", JSONObject(v).toString()) }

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

    var deleted: Set<String>
        get() = p.getStringSet("packages_deleted", null).orEmpty().toSet()
        set(v) = p.edit { putStringSet("packages_deleted", v) }

    var snapshot: Snapshot?
        get() = try {
            p.getString("snapshot", null)?.let { read(JSONObject(it)) }
        } catch (_: JSONException) {
            null
        } catch (_: IllegalArgumentException) {
            null
        }
        set(v) = p.edit { putString("snapshot", v?.let { write(it).toString() }) }

    var look: Look?
        get() = try {
            p.getString("look", null)?.let { Look.read(it) }
        } catch (_: JSONException) {
            null
        }
        set(v) = p.edit { putString("look", v?.written()) }

    private fun write(s: Snapshot) = JSONObject().apply {
        put("at", s.at)
        with(s.hello) {
            put("hello", JSONArray(listOf(protocol, engine, flags, frame, window, total, free, packageMost, faces, facesMost, firmware, apps, appsMost, themes, themesMost)))
        }
        put("items", JSONArray(s.items.map { JSONArray(listOf(it.id, it.name, it.version, it.size, it.kind.name, it.shown, it.error)) }))
    }

    private fun read(o: JSONObject): Snapshot {
        val h = o.getJSONArray("hello")
        val hello = Hello(
            h.getInt(0), h.getInt(1), h.getInt(2), h.getInt(3), h.getInt(4), h.getLong(5), h.getLong(6), h.getLong(7),
            h.getInt(8), h.getInt(9), h.getString(10), h.getInt(11), h.getInt(12), h.getInt(13), h.getInt(14),
        )
        val l = o.getJSONArray("items")
        val items = List(l.length()) {
            val i = l.getJSONArray(it)
            Installed(i.getString(0), i.getString(1), i.getLong(2), i.getLong(3), Kind.valueOf(i.getString(4)), i.getBoolean(5), i.getString(6))
        }
        return Snapshot(hello, items, o.getLong("at"))
    }
}
