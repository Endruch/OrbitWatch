package com.orbitwatch.android.phone

import android.content.Context
import android.content.pm.PackageManager
import android.graphics.Bitmap
import android.graphics.Canvas
import android.graphics.Color
import android.graphics.Paint
import android.graphics.Rect
import com.orbitwatch.android.protocol.Item
import com.orbitwatch.android.protocol.Picture
import com.orbitwatch.android.protocol.PictureRef
import com.orbitwatch.android.protocol.idOf
import kotlin.math.ceil

class Pictures(private val context: Context, private val line: Int, private val side: Int) {
    private class Shape(val width: Int, val color: Boolean, val size: Float)

    private val shapes = HashMap<String, Shape?>()
    private val icons = HashMap<Int, String>()

    private fun paint(size: Float) = Paint(Paint.ANTI_ALIAS_FLAG or Paint.SUBPIXEL_TEXT_FLAG).apply {
        textSize = size
        color = Color.WHITE
    }

    @Synchronized
    fun ref(s: String): PictureRef? {
        if (shapes.size > 4000) shapes.clear()
        val shape = shapes.getOrPut(s) { shape(s) } ?: return null
        return PictureRef(idOf("text:$s"), shape.width)
    }

    private fun shape(s: String): Shape? {
        val plain = paint(line * 26f / 30)
        val wide = plain.measureText(s)
        if (wide < 1) return null
        val size = plain.textSize * minOf(1f, WIDEST / wide)
        val width = ceil(paint(size).measureText(s)).toInt().coerceIn(1, WIDEST)
        val probe = draw(s, width, size, false)
        val colored = probe.any { Color.alpha(it) > 96 && minOf(Color.red(it), Color.green(it), Color.blue(it)) < 240 }
        if (!colored) return if (probe.any { Color.alpha(it) > 0 }) Shape(width, false, size) else null
        val fit = size * minOf(1f, (line - 2f) / width)
        return Shape(ceil(paint(fit).measureText(s)).toInt().coerceIn(1, WIDEST), true, fit)
    }

    private fun draw(s: String, width: Int, size: Float, middle: Boolean): IntArray {
        val p = paint(size)
        val base = if (middle) Rect().also { p.getTextBounds(s, 0, s.length, it) }.let { (line - it.height()) / 2f - it.top } else line * 24f / 30
        return pixels(width, line) { it.drawText(s, 0f, base, p) }
    }

    private fun pixels(w: Int, h: Int, f: (Canvas) -> Unit): IntArray {
        val b = Bitmap.createBitmap(w, h, Bitmap.Config.ARGB_8888)
        f(Canvas(b))
        return IntArray(w * h).also {
            b.getPixels(it, 0, w, 0, 0, w, h)
            b.recycle()
        }
    }

    @Synchronized
    fun text(id: Int, s: String): Item? {
        val shape = shapes.getOrPut(s) { shape(s) } ?: return null
        return Picture.of(shape.width, line, shape.color, draw(s, shape.width, shape.size, shape.color)).item(id)
    }

    @Synchronized
    fun icon(app: String): Int {
        val at = try {
            context.packageManager.getPackageInfo(app, 0).lastUpdateTime
        } catch (_: PackageManager.NameNotFoundException) {
            return 0
        }
        return idOf("icon:$app:$at").also { icons[it] = app }
    }

    @Synchronized
    fun iconItem(id: Int): Item? {
        val app = icons[id] ?: return null
        val d = try {
            context.packageManager.getApplicationIcon(app)
        } catch (_: PackageManager.NameNotFoundException) {
            return null
        }
        d.setBounds(0, 0, side, side)
        return Picture.of(side, side, true, pixels(side, side) { d.draw(it) }).item(id)
    }

    private companion object {
        const val WIDEST = 200
    }
}
