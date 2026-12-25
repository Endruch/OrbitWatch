package com.orbitwatch.android.engine

import android.graphics.Bitmap
import kotlinx.coroutines.asCoroutineDispatcher
import kotlinx.coroutines.withContext
import java.time.ZonedDateTime
import java.util.concurrent.Executors

class PackageError(val reason: String) : Exception(reason)

data class About(val id: String, val name: String, val app: Boolean, val version: Long, val engine: Int)

data class FaceInput(val at: ZonedDateTime, val battery: Int, val hours24: Boolean, val connected: Boolean) {
    fun packed() = intArrayOf(
        at.year, at.hour, at.minute, at.second, at.dayOfWeek.value % 7, at.dayOfMonth, at.monthValue - 1,
        battery, 0, if (hours24) 1 else 0, 1, if (connected) 2 else 1,
    )
}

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

    private external fun open(pack: ByteArray, about: Array<String?>): Long
    private external fun close(handle: Long)
    private external fun draw(handle: Long, state: IntArray, preview: Boolean, background: Int, out: IntArray): String?

    class Running internal constructor(internal var handle: Long, val about: About)

    suspend fun start(pack: ByteArray): Running = withContext(thread) { startNow(pack) }

    suspend fun stop(running: Running) = withContext(thread) { stopNow(running) }

    suspend fun face(running: Running, input: FaceInput): Bitmap = withContext(thread) { faceNow(running, input) }

    suspend fun <T> once(pack: ByteArray, use: (Running) -> T): T = withContext(thread) {
        val running = startNow(pack)
        try {
            use(running)
        } finally {
            stopNow(running)
        }
    }

    suspend fun check(pack: ByteArray): About = once(pack) { it.about }

    suspend fun face(pack: ByteArray, input: FaceInput): Bitmap = once(pack) { faceNow(it, input) }

    suspend fun icon(pack: ByteArray, input: FaceInput): Bitmap = once(pack) {
        paint(it, input, true, 0x1C1E22)
        val left = (WIDTH - ICON) / 2
        val top = (HEIGHT - ICON) / 2
        Bitmap.createBitmap(pixels, top * WIDTH + left, WIDTH, ICON, ICON, Bitmap.Config.ARGB_8888)
    }

    private fun startNow(pack: ByteArray): Running {
        val words = arrayOfNulls<String>(6)
        val handle = open(pack, words)
        if (handle == 0L) throw PackageError(words[0].orEmpty())
        return Running(handle, About(words[1]!!, words[2]!!, words[3] == "app", words[4]!!.toLong(), words[5]!!.toInt()))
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
