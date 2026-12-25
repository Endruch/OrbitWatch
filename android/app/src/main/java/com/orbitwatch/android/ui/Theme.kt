package com.orbitwatch.android.ui

import android.graphics.Typeface
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.darkColorScheme
import androidx.compose.runtime.Composable
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.setValue
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.text.TextStyle
import androidx.compose.ui.text.font.FontFamily
import androidx.compose.ui.unit.sp
import com.orbitwatch.android.data.Look
import com.orbitwatch.android.data.THEMES

object Ink {
    private var chosen by mutableStateOf(THEMES[0].look)
    private var tried by mutableStateOf<Look?>(null)
    private val look get() = tried ?: chosen

    fun wear(l: Look) {
        chosen = l
    }

    fun tryOn(l: Look?) {
        tried = l
    }

    val black get() = Color(look.bg)
    val bar get() = Color(look.shade)
    val panel get() = Color(look.pane)
    val line get() = Color(look.line)
    val white get() = Color(look.ink)
    val dim get() = Color(look.quiet)
    val track get() = Color(look.track)
    val blue get() = Color(look.accent)
    val link get() = Color(look.link)
    val orange get() = Color(look.second)
}

private val narrow = FontFamily(Typeface.create("sans-serif-condensed", Typeface.BOLD))

object Words {
    val title get() = TextStyle(fontFamily = narrow, fontSize = 34.sp, color = Ink.white)
    val head get() = TextStyle(fontFamily = narrow, fontSize = 28.sp, color = Ink.white)
    val huge get() = TextStyle(fontFamily = narrow, fontSize = 72.sp, color = Ink.white)
    val row get() = TextStyle(fontSize = 17.sp, color = Ink.white)
    val small get() = TextStyle(fontSize = 15.sp, color = Ink.dim)
    val tab get() = TextStyle(fontSize = 13.sp, color = Ink.dim)
}

@Composable
fun OrbitTheme(content: @Composable () -> Unit) = MaterialTheme(
    colorScheme = darkColorScheme(
        primary = Ink.blue, onPrimary = Ink.black, background = Ink.black, onBackground = Ink.white, surface = Ink.black, onSurface = Ink.white,
        surfaceContainerHigh = Ink.panel, onSurfaceVariant = Ink.dim, outline = Ink.track,
    ),
    content = content,
)
