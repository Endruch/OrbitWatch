package com.orbitwatch.android.engine

import android.graphics.Bitmap
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.sync.Mutex
import kotlinx.coroutines.sync.withLock
import kotlinx.coroutines.withContext

enum class WatchScreen { SETTINGS, DISPLAY, APPS }

object Screens {
    private val turn = Mutex()
    private val pixels = IntArray(Engine.WIDTH * Engine.HEIGHT)

    init {
        System.loadLibrary("screens")
    }

    private external fun draw(screen: Int, words: ByteArray, colors: IntArray, battery: Int, hours24: Boolean, link: Boolean, out: IntArray)

    suspend fun picture(screen: WatchScreen, words: ByteArray, colors: List<Int>, battery: Int?, hours24: Boolean, link: Boolean): Bitmap = turn.withLock {
        withContext(Dispatchers.Default) {
            draw(screen.ordinal, words, colors.toIntArray(), battery ?: -1, hours24, link, pixels)
            Bitmap.createBitmap(pixels, Engine.WIDTH, Engine.HEIGHT, Bitmap.Config.ARGB_8888)
        }
    }
}
