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
import java.io.File
import java.io.IOException

class Package(val about: About, val bytes: ByteArray, val imported: Boolean) {
    val id get() = about.id
    val name get() = about.name
    val app get() = about.app

    fun same(i: Installed) = i.id == id && i.app == app && i.version == about.version && i.size == bytes.size.toLong()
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
        dir.mkdirs()
        val part = File(dir, "${p.id}.part")
        part.writeBytes(bytes)
        if (!part.renameTo(File(dir, "${p.id}.owp"))) throw IOException("not saved")
        load()
        p
    }

    suspend fun forget(p: Package) = withContext(Dispatchers.IO) {
        File(dir, "${p.id}.owp").delete()
        load()
    }
}
