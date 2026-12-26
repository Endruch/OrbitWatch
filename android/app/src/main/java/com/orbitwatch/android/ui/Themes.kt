package com.orbitwatch.android.ui

import android.graphics.Bitmap
import android.text.format.DateFormat
import androidx.compose.foundation.Image
import androidx.compose.foundation.horizontalScroll
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.rememberScrollState
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.ui.Modifier
import androidx.compose.ui.graphics.FilterQuality
import androidx.compose.ui.graphics.asImageBitmap
import androidx.compose.ui.layout.ContentScale
import androidx.compose.ui.platform.LocalConfiguration
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.text.style.TextAlign
import androidx.compose.ui.unit.Dp
import androidx.compose.ui.unit.dp
import com.orbitwatch.android.R
import com.orbitwatch.android.WatchState
import com.orbitwatch.android.data.Package
import com.orbitwatch.android.engine.Screens
import com.orbitwatch.android.engine.WatchScreen
import kotlinx.coroutines.delay

@Composable
fun ThemeCover(pack: Package?, name: String, s: WatchState, width: Dp, chosen: Boolean = false) {
    val banner = pack?.banner ?: return ThemePicture(pack, name, s, width, chosen)
    WatchFrame(width, chosen) { Image(banner.asImageBitmap(), name, Modifier.fillMaxSize(), contentScale = ContentScale.Crop, filterQuality = FilterQuality.Medium) }
}

@Composable
fun ThemePicture(pack: Package?, name: String, s: WatchState, width: Dp, chosen: Boolean = false, screen: WatchScreen = WatchScreen.DISPLAY) {
    val colors = pack?.look?.forWatch
    var picture by remember { mutableStateOf<Bitmap?>(null) }
    val context = LocalContext.current
    val words = remember(LocalConfiguration.current) { context.resources.openRawResource(R.raw.watch).use { it.readBytes() } }
    val input = faceInput(s)
    val hours24 = DateFormat.is24HourFormat(context)
    if (colors != null) LaunchedEffect(screen, pack, colors, s.battery, s.ready, hours24, words) {
        do {
            picture = Screens.picture(screen, pack.bytes, words, colors, input())
            delay(60_000 - System.currentTimeMillis() % 60_000)
        } while (screen == WatchScreen.CHARGE)
    }
    WatchFrame(width, chosen) {
        val p = picture
        if (colors == null) Text(name, Modifier.padding(8.dp), style = Words.small, textAlign = TextAlign.Center)
        else if (p != null) Image(p.asImageBitmap(), name, Modifier.fillMaxSize(), contentScale = ContentScale.FillBounds, filterQuality = FilterQuality.Medium)
    }
}

@Composable
fun ThemePictures(pack: Package, s: WatchState) = Row(Modifier.horizontalScroll(rememberScrollState()), Arrangement.spacedBy(16.dp)) {
    if (pack.banner != null) ThemeCover(pack, pack.name, s, 170.dp)
    for (w in listOf(WatchScreen.APPS, WatchScreen.SETTINGS, WatchScreen.DISPLAY, WatchScreen.NOTES, WatchScreen.CHARGE)) ThemePicture(pack, pack.name, s, 170.dp, screen = w)
}
