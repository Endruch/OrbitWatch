package com.orbitwatch.android.engine

import android.graphics.Bitmap
import kotlinx.coroutines.asCoroutineDispatcher
import kotlinx.coroutines.withContext
import java.util.concurrent.Executors

enum class WatchScreen { SETTINGS, DISPLAY, APPS, NOTES, CHARGE }

object Screens {
    private val thread = Executors.newSingleThreadExecutor { Thread(null, it, "screens", 1L shl 20) }.asCoroutineDispatcher()
    private val pixels = IntArray(Engine.WIDTH * Engine.HEIGHT)

    init {
        System.loadLibrary("screens")
    }

    private external fun draw(screen: Int, pack: ByteArray, words: ByteArray, colors: IntArray, state: IntArray, out: IntArray)

    suspend fun picture(screen: WatchScreen, pack: ByteArray, words: ByteArray, colors: List<Int>, input: FaceInput): Bitmap = withContext(thread) {
        draw(screen.ordinal, pack, words, colors.toIntArray(), input.packed(), pixels)
        Bitmap.createBitmap(pixels, Engine.WIDTH, Engine.HEIGHT, Bitmap.Config.ARGB_8888)
    }
}
