package com.orbitwatch.android.data

import android.content.Context
import android.net.Uri
import android.util.Log
import com.orbitwatch.android.engine.About
import com.orbitwatch.android.engine.Engine
import com.orbitwatch.android.engine.PackageError
import com.orbitwatch.android.protocol.Installed
import com.orbitwatch.android.protocol.PACKAGE_MOST
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.flow.MutableStateFlow
import kotlinx.coroutines.flow.StateFlow
import kotlinx.coroutines.withContext
import org.json.JSONObject
import java.io.ByteArrayOutputStream
import java.io.File
import java.io.IOException
import java.nio.ByteBuffer
import java.nio.ByteOrder

class Package(val about: About, val bytes: ByteArray, val imported: Boolean) {
    val id get() = about.id
    val name get() = about.name
    val app get() = about.app
    val styled get() = !about.app && about.engine >= 3

    fun same(i: Installed) = i.id == id && i.app == app && i.version == about.version && i.size == bytes.size.toLong()
}

fun renamed(pack: ByteArray, id: String, name: String): ByteArray {
    val b = ByteBuffer.wrap(pack, 4, pack.size - 4).order(ByteOrder.LITTLE_ENDIAN)
    val files = List(b.getShort().toInt()) { ByteArray(b.get().toInt()).also { n -> b.get(n) } to b.getInt() }
    var at = b.position()
    val whole = files.mapIndexed { i, (file, size) ->
        at = at + 3 and 3.inv()
        val body = pack.copyOfRange(at, at + size)
        at += size
        file to if (i == 0) JSONObject(String(body)).put("id", id).put("name", name).toString().toByteArray() else body
    }
    val out = ByteArrayOutputStream()
    fun number(v: Int, n: Int) = repeat(n) { out.write(v shr 8 * it and 0xFF) }
    out.write(pack, 0, 4)
    number(whole.size, 2)
    for ((file, body) in whole) {
        out.write(file.size)
        out.write(file)
        number(body.size, 4)
    }
    for ((_, body) in whole) {
        while (out.size() % 4 != 0) out.write(0)
        out.write(body)
    }
    return out.toByteArray()
}

class Library(private val context: Context) {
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
        Package(Engine.check(b), b, imported)
    } catch (e: PackageError) {
        Log.w("OrbitWatch", "package $name: ${e.reason}")
        null
    } catch (e: IOException) {
        Log.w("OrbitWatch", "package $name", e)
        null
    }

    private fun join(ours: List<Package>, added: List<Package>): List<Package> {
        val ids = added.map { it.id }.toSet()
        return (ours.filter { it.id !in ids } + added).sortedBy { it.name.lowercase() }
    }

    fun of(i: Installed) = all.value.firstOrNull { it.same(i) }

    suspend fun import(uri: Uri): Package = withContext(Dispatchers.IO) {
        val bytes = context.contentResolver.openInputStream(uri)?.use { it.readNBytes(PACKAGE_MOST + 1) } ?: throw IOException("no file")
        if (bytes.size > PACKAGE_MOST) throw PackageError("package too big")
        val p = Package(Engine.check(bytes), bytes, true)
        save(p)
        p
    }

    suspend fun copy(p: Package, taken: Set<String>): Package = withContext(Dispatchers.IO) {
        val ids = taken + all.value.map { it.id }
        val id = p.id.replace(Regex("-\\d+$"), "")
        val name = p.name.replace(Regex(" \\d+$"), "")
        val n = (2..999).first { "${id.take(20)}-$it" !in ids }
        val bytes = renamed(p.bytes, "${id.take(20)}-$n", "${name.take(16)} $n")
        val made = Package(Engine.check(bytes), bytes, true)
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
        File(dir, "${p.id}.owp").delete()
        load()
    }
}
