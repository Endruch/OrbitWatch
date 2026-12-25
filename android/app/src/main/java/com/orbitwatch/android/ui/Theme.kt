package com.orbitwatch.android.ui

import android.graphics.Typeface
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.darkColorScheme
import androidx.compose.runtime.Composable
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.text.TextStyle
import androidx.compose.ui.text.font.FontFamily
import androidx.compose.ui.unit.sp

object Ink {
    val black = Color(0xFF000000)
    val panel = Color(0xFF1C1E22)
    val line = Color(0xFF23282E)
    val white = Color(0xFFFFFFFF)
    val dim = Color(0xFF9AA0AA)
    val track = Color(0xFF4A4D55)
    val blue = Color(0xFF4C8DFF)
    val link = Color(0xFF7EAEFF)
    val orange = Color(0xFFFF9F43)
    val red = Color(0xFFFF6961)
}

private val narrow = FontFamily(Typeface.create("sans-serif-condensed", Typeface.BOLD))

object Words {
    val title = TextStyle(fontFamily = narrow, fontSize = 34.sp, color = Ink.white)
    val head = TextStyle(fontFamily = narrow, fontSize = 28.sp, color = Ink.white)
    val huge = TextStyle(fontFamily = narrow, fontSize = 72.sp, color = Ink.white)
    val row = TextStyle(fontSize = 17.sp, color = Ink.white)
    val small = TextStyle(fontSize = 15.sp, color = Ink.dim)
    val tab = TextStyle(fontSize = 13.sp, color = Ink.dim)
}

@Composable
fun OrbitTheme(content: @Composable () -> Unit) = MaterialTheme(
    colorScheme = darkColorScheme(
        primary = Ink.blue, onPrimary = Ink.black, background = Ink.black, onBackground = Ink.white, surface = Ink.black, onSurface = Ink.white,
        surfaceContainerHigh = Ink.panel, onSurfaceVariant = Ink.dim, outline = Ink.track,
    ),
    content = content,
)
