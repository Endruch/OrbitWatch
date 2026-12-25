package com.orbitwatch.android.ui

import android.graphics.Bitmap
import android.text.format.DateFormat
import androidx.compose.foundation.Image
import androidx.compose.foundation.background
import androidx.compose.foundation.border
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.aspectRatio
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.layout.width
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.produceState
import androidx.compose.runtime.remember
import androidx.compose.runtime.rememberUpdatedState
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.FilterQuality
import androidx.compose.ui.graphics.asImageBitmap
import androidx.compose.ui.layout.ContentScale
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.text.style.TextAlign
import androidx.compose.ui.unit.Dp
import androidx.compose.ui.unit.dp
import androidx.lifecycle.Lifecycle
import androidx.lifecycle.compose.LocalLifecycleOwner
import androidx.lifecycle.compose.collectAsStateWithLifecycle
import androidx.lifecycle.repeatOnLifecycle
import com.orbitwatch.android.Hub
import com.orbitwatch.android.WatchState
import com.orbitwatch.android.data.Package
import com.orbitwatch.android.engine.Engine
import com.orbitwatch.android.engine.FaceInput
import com.orbitwatch.android.engine.PackageError
import com.orbitwatch.android.protocol.Style
import kotlinx.coroutines.NonCancellable
import kotlinx.coroutines.delay
import kotlinx.coroutines.withContext
import java.time.ZonedDateTime

@Composable
fun faceInput(s: WatchState): () -> FaceInput {
    val c = LocalContext.current
    val now by rememberUpdatedState(s)
    return remember(c) { { FaceInput(ZonedDateTime.now(), now.battery ?: -1, DateFormat.is24HourFormat(c), now.ready) } }
}

@Composable
fun WatchFrame(width: Dp, chosen: Boolean = false, content: @Composable () -> Unit) {
    val rim = width * 0.035f
    val inside = width - rim * 2
    val corner = inside * Engine.CORNER.toFloat() / Engine.WIDTH
    Box(
        Modifier.width(width).clip(RoundedCornerShape(corner + rim)).background(Color(0xFF0D0F12))
            .border(if (chosen) 3.dp else 1.5.dp, if (chosen) Ink.blue else Color(0xFF3C424B), RoundedCornerShape(corner + rim)).padding(rim),
    ) {
        Box(Modifier.width(inside).aspectRatio(Engine.WIDTH.toFloat() / Engine.HEIGHT).clip(RoundedCornerShape(corner)).background(Ink.black), Alignment.Center) { content() }
    }
}

@Composable
fun Face(pack: Package?, name: String, width: Dp, input: () -> FaceInput, chosen: Boolean = false, live: Boolean = false) {
    var picture by remember(pack) { mutableStateOf<Bitmap?>(null) }
    var error by remember(pack) { mutableStateOf("") }
    val owner = LocalLifecycleOwner.current
    val styles by Hub.styles.collectAsStateWithLifecycle()
    val style = pack?.let { styles[it.id] } ?: Style()
    if (pack != null) LaunchedEffect(pack, live, style) {
        owner.lifecycle.repeatOnLifecycle(Lifecycle.State.STARTED) {
            try {
                if (live) {
                    val running = Engine.start(pack.bytes, style)
                    try {
                        while (true) {
                            picture = Engine.face(running, input())
                            delay(1000 - System.currentTimeMillis() % 1000)
                        }
                    } finally {
                        withContext(NonCancellable) { Engine.stop(running) }
                    }
                } else while (true) {
                    picture = Engine.face(pack.bytes, style, input())
                    delay(60_000 - System.currentTimeMillis() % 60_000)
                }
            } catch (e: PackageError) {
                error = e.reason
            }
        }
    }
    WatchFrame(width, chosen) {
        val p = picture
        if (p != null) Image(p.asImageBitmap(), name, Modifier.fillMaxSize(), contentScale = ContentScale.FillBounds, filterQuality = FilterQuality.Medium)
        else if (pack == null || error.isNotEmpty()) Text(name, Modifier.padding(8.dp), style = Words.small, textAlign = TextAlign.Center)
    }
}

@Composable
fun AppIcon(pack: Package?, name: String, input: () -> FaceInput, size: Dp = 52.dp) {
    val picture by produceState<Bitmap?>(null, pack) {
        value = pack?.let {
            try {
                Engine.icon(it.bytes, input())
            } catch (_: PackageError) {
                null
            }
        }
    }
    Box(Modifier.size(size).clip(RoundedCornerShape(size * 0.3f)).background(Ink.panel), Alignment.Center) {
        val p = picture
        if (p != null) Image(p.asImageBitmap(), null, Modifier.fillMaxSize(), filterQuality = FilterQuality.Medium)
        else Text(name.take(1), style = Words.head)
    }
}
