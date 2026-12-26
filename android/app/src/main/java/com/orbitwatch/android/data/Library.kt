package com.orbitwatch.android.data

import android.content.Context
import android.graphics.Bitmap
import android.graphics.BitmapFactory
import android.net.Uri
import android.util.Log
import com.orbitwatch.android.engine.About
import com.orbitwatch.android.engine.Engine
import com.orbitwatch.android.engine.PackageError
import com.orbitwatch.android.protocol.Installed
import com.orbitwatch.android.protocol.Kind
import com.orbitwatch.android.protocol.PACKAGE_MOST
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.flow.MutableStateFlow
import kotlinx.coroutines.flow.StateFlow
import kotlinx.coroutines.withContext
import org.json.JSONException
import org.json.JSONObject
import java.io.ByteArrayOutputStream
import java.io.File
import java.io.IOException
import java.nio.ByteBuffer
import java.nio.ByteOrder

class Package(val about: About, val bytes: ByteArray, val imported: Boolean, val look: Look? = null, val deleted: Boolean = false, val banner: Bitmap? = null) {
    val id get() = about.id
    val name get() = about.name
    val kind get() = about.kind
    val styled get() = kind == Kind.FACE && about.engine >= 3

    fun same(i: Installed) = i.id == id && i.kind == kind && i.version == about.version && i.size == bytes.size.toLong()
}

private fun files(pack: ByteArray): List<Pair<String, ByteArray>> {
    val b = ByteBuffer.wrap(pack, 4, pack.size - 4).order(ByteOrder.LITTLE_ENDIAN)
    val files = List(b.getShort().toInt()) { String(ByteArray(b.get().toInt()).also { n -> b.get(n) }) to b.getInt() }
    var at = b.position()
    return files.map { (file, size) ->
        at = at + 3 and 3.inv()
        file to pack.copyOfRange(at, at + size).also { at += size }
    }
}

fun renamed(pack: ByteArray, id: String, name: String): ByteArray {
    val whole = files(pack).mapIndexed { i, (file, body) -> file to if (i == 0) JSONObject(String(body)).put("id", id).put("name", name).toString().toByteArray() else body }
    val out = ByteArrayOutputStream()
    fun number(v: Int, n: Int) = repeat(n) { out.write(v shr 8 * it and 0xFF) }
    out.write(pack, 0, 4)
    number(whole.size, 2)
    for ((file, body) in whole) {
        out.write(file.length)
        out.write(file.toByteArray())
        number(body.size, 4)
    }
    for ((_, body) in whole) {
        while (out.size() % 4 != 0) out.write(0)
        out.write(body)
    }
    return out.toByteArray()
}

private const val BANNER_MOST = 1024

private fun banner(jpg: ByteArray): Bitmap? {
    val size = BitmapFactory.Options().apply { inJustDecodeBounds = true }
    BitmapFactory.decodeByteArray(jpg, 0, jpg.size, size)
    if (size.outWidth !in 1..BANNER_MOST || size.outHeight !in 1..BANNER_MOST) return null
    return BitmapFactory.decodeByteArray(jpg, 0, jpg.size)
}

private suspend fun packed(bytes: ByteArray, imported: Boolean, deleted: Set<String> = emptySet()): Package {
    val about = Engine.check(bytes)
    val look = if (about.kind == Kind.THEME) try {
        Look.read(String(files(bytes).first { it.first == "theme.json" }.second))
    } catch (_: JSONException) {
        throw PackageError("bad theme.json")
    } else null
    val banner = if (about.kind == Kind.THEME) files(bytes).firstOrNull { it.first == "banner.jpg" }?.second?.let(::banner) else null
    return Package(about, bytes, imported, look, about.id in deleted, banner)
}

fun List<Package>.themes() = count { it.kind == Kind.THEME && !it.deleted }

class Library(private val context: Context, private val store: Store) {
    private val dir = File(context.filesDir, "packages")
    private val all = MutableStateFlow<List<Package>>(emptyList())
    val packages: StateFlow<List<Package>> = all

    suspend fun load() = withContext(Dispatchers.IO) {
        val ours = context.assets.list("packages").orEmpty().sorted().mapNotNull { read(it, false) { context.assets.open("packages/$it").use { s -> s.readBytes() } } }
        val added = dir.listFiles().orEmpty().filter { it.extension == "owp" }.sortedBy { it.name }.mapNotNull { read(it.name, true) { it.readBytes() } }
        all.value = join(ours, added)
    }

    private suspend fun read(name: String, imported: Boolean, bytes: () -> ByteArray): Package? = try {
        val b = bytes()
        packed(b, imported, if (imported) emptySet() else store.deleted)
    } catch (e: PackageError) {
        Log.w("OrbitWatch", "package $name: ${e.reason}")
        null
    } catch (e: IOException) {
        Log.w("OrbitWatch", "package $name", e)
        null
    }

    private fun join(ours: List<Package>, added: List<Package>): List<Package> {
        val newer = ours.filter { o -> !o.deleted && added.any { it.id == o.id && it.kind == o.kind && it.about.version < o.about.version } }.map { it.id }.toSet()
        val kept = added.filter { it.id !in newer }
        val ids = kept.map { it.id }.toSet()
        val whole = (ours.filter { it.id !in ids } + kept).sortedBy { it.name.lowercase() }
        return if (whole.themes() > 0) whole else whole.map { if (it.kind == Kind.THEME) Package(it.about, it.bytes, it.imported, it.look, banner = it.banner) else it }
    }

    fun of(i: Installed) = all.value.firstOrNull { it.same(i) }

    suspend fun import(uri: Uri): Package = withContext(Dispatchers.IO) {
        val bytes = context.contentResolver.openInputStream(uri)?.use { it.readNBytes(PACKAGE_MOST + 1) } ?: throw IOException("no file")
        if (bytes.size > PACKAGE_MOST) throw PackageError("package too big")
        val p = packed(bytes, true)
        save(p)
        p
    }

    suspend fun copy(p: Package, taken: Set<String>): Package = withContext(Dispatchers.IO) {
        val ids = taken + all.value.map { it.id }
        val id = p.id.replace(Regex("-\\d+$"), "")
        val name = p.name.replace(Regex(" \\d+$"), "")
        val n = (2..999).first { "${id.take(20)}-$it" !in ids }
        val bytes = renamed(p.bytes, "${id.take(20)}-$n", "${name.take(16)} $n")
        val made = packed(bytes, true)
        save(made)
        made
    }

    private suspend fun save(p: Package) {
        dir.mkdirs()
        val part = File(dir, "${p.id}.part")
        part.writeBytes(p.bytes)
        if (!part.renameTo(File(dir, "${p.id}.owp"))) throw IOException("not saved")
        load()
    }

    suspend fun forget(p: Package) = withContext(Dispatchers.IO) {
        if (p.kind == Kind.THEME && all.value.themes() < 2) return@withContext
        if ("${p.id}.owp" in context.assets.list("packages").orEmpty()) store.deleted += p.id
        File(dir, "${p.id}.owp").delete()
        load()
    }

    suspend fun restore() = withContext(Dispatchers.IO) {
        store.deleted = emptySet()
        load()
    }
}
