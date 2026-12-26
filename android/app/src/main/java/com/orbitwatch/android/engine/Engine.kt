package com.orbitwatch.android.engine

import android.graphics.Bitmap
import com.orbitwatch.android.protocol.Kind
import com.orbitwatch.android.protocol.Style
import kotlinx.coroutines.asCoroutineDispatcher
import kotlinx.coroutines.withContext
import java.time.ZonedDateTime
import java.util.Locale
import java.util.concurrent.Executors

class PackageError(val reason: String) : Exception(reason)

data class About(val id: String, val name: String, val kind: Kind, val version: Long, val engine: Int)

data class FaceInput(val at: ZonedDateTime, val battery: Int, val hours24: Boolean, val connected: Boolean) {
    fun packed() = intArrayOf(
        at.year, at.hour, at.minute, at.second, at.dayOfWeek.value % 7, at.dayOfMonth, at.monthValue - 1,
        battery, 0, if (hours24) 1 else 0, 1, if (connected) 2 else 1,
    )
}

class PartBox(val name: String, val drawn: Boolean, val fixed: Boolean, val left: Int, val top: Int, val right: Int, val bottom: Int) {
    val added get() = if (name.startsWith("+")) name.substring(1).toInt() else -1
    val area get() = (right - left) * (bottom - top)
}

class ColorSlot(val name: String, val own: Int, val now: Int)

class Scene(val picture: Bitmap, val parts: List<PartBox>, val colors: List<ColorSlot>)

object Engine {
    const val WIDTH = 410
    const val HEIGHT = 502
    const val CORNER = 114
    const val ICON = 52

    private val thread = Executors.newSingleThreadExecutor { Thread(null, it, "faces", 1L shl 20) }.asCoroutineDispatcher()
    private val pixels = IntArray(WIDTH * HEIGHT)

    init {
        System.loadLibrary("orbit")
    }

    private external fun open(pack: ByteArray, style: ByteArray, about: Array<String?>): Long
    private external fun theme(pack: ByteArray, about: Array<String?>): Boolean
    private external fun parts(handle: Long): Array<String>
    private external fun close(handle: Long)
    private external fun draw(handle: Long, state: IntArray, preview: Boolean, background: Int, out: IntArray): String?

    class Running internal constructor(internal var handle: Long, val about: About)

    suspend fun start(pack: ByteArray, style: Style): Running = withContext(thread) { startNow(pack, style) }

    suspend fun stop(running: Running) = withContext(thread) { stopNow(running) }

    suspend fun face(running: Running, input: FaceInput): Bitmap = withContext(thread) { faceNow(running, input) }

    suspend fun <T> once(pack: ByteArray, style: Style = Style(), use: (Running) -> T): T = withContext(thread) {
        val running = startNow(pack, style)
        try {
            use(running)
        } finally {
            stopNow(running)
        }
    }

    suspend fun check(pack: ByteArray): About {
        val words = arrayOfNulls<String>(6)
        if (!withContext(thread) { theme(pack, words) }) return once(pack) { it.about }
        words[0]?.let { throw PackageError(it) }
        return about(words)
    }

    private fun about(words: Array<String?>) = About(words[1]!!, words[2]!!, Kind.valueOf(words[3]!!.uppercase(Locale.ROOT)), words[4]!!.toLong(), words[5]!!.toInt())

    suspend fun face(pack: ByteArray, style: Style, input: FaceInput): Bitmap = once(pack, style) { faceNow(it, input) }

    suspend fun scene(pack: ByteArray, style: Style, input: FaceInput): Scene = once(pack, style) {
        val picture = faceNow(it, input)
        val words = parts(it.handle).map { s -> s.split(' ') }
        Scene(
            picture,
            words.filter { w -> w[0] == "part" }.map { w -> PartBox(w[1], w[2] == "1", w[3] == "1", w[4].toInt(), w[5].toInt(), w[6].toInt(), w[7].toInt()) },
            words.filter { w -> w[0] == "color" }.map { w -> ColorSlot(w[1], w[2].toInt(), w[3].toInt()) },
        )
    }

    suspend fun icon(pack: ByteArray, input: FaceInput): Bitmap = once(pack) {
        paint(it, input, true, 0x1C1E22)
        val left = (WIDTH - ICON) / 2
        val top = (HEIGHT - ICON) / 2
        Bitmap.createBitmap(pixels, top * WIDTH + left, WIDTH, ICON, ICON, Bitmap.Config.ARGB_8888)
    }

    private fun startNow(pack: ByteArray, style: Style): Running {
        val words = arrayOfNulls<String>(6)
        val handle = open(pack, style.packed(), words)
        if (handle == 0L) throw PackageError(words[0].orEmpty())
        return Running(handle, about(words))
    }

    private fun stopNow(running: Running) {
        if (running.handle != 0L) close(running.handle)
        running.handle = 0
    }

    private fun faceNow(running: Running, input: FaceInput): Bitmap {
        paint(running, input, false, 0)
        return Bitmap.createBitmap(pixels, WIDTH, HEIGHT, Bitmap.Config.ARGB_8888)
    }

    private fun paint(running: Running, input: FaceInput, preview: Boolean, background: Int) {
        if (running.handle == 0L) throw PackageError("closed")
        draw(running.handle, input.packed(), preview, background, pixels)?.let { throw PackageError(it) }
    }
}
