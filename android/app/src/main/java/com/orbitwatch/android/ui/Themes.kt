package com.orbitwatch.android.ui

import android.graphics.Bitmap
import android.text.format.DateFormat
import androidx.compose.foundation.Image
import androidx.compose.foundation.background
import androidx.compose.foundation.border
import androidx.compose.foundation.clickable
import androidx.compose.foundation.horizontalScroll
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.PaddingValues
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.lazy.grid.GridCells
import androidx.compose.foundation.lazy.grid.GridItemSpan
import androidx.compose.foundation.lazy.grid.LazyVerticalGrid
import androidx.compose.foundation.lazy.grid.items
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.selection.selectable
import androidx.compose.foundation.shape.CircleShape
import androidx.compose.foundation.verticalScroll
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.DisposableEffect
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.saveable.rememberSaveable
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.FilterQuality
import androidx.compose.ui.graphics.asImageBitmap
import androidx.compose.ui.layout.ContentScale
import androidx.compose.ui.platform.LocalConfiguration
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.res.stringResource
import androidx.compose.ui.semantics.Role
import androidx.compose.ui.semantics.contentDescription
import androidx.compose.ui.semantics.semantics
import androidx.compose.ui.text.style.TextAlign
import androidx.compose.ui.unit.Dp
import androidx.compose.ui.unit.dp
import com.orbitwatch.android.Hub
import com.orbitwatch.android.R
import com.orbitwatch.android.WatchState
import com.orbitwatch.android.data.ACCENTS
import com.orbitwatch.android.data.Choice
import com.orbitwatch.android.data.Look
import com.orbitwatch.android.data.Package
import com.orbitwatch.android.data.SECONDS
import com.orbitwatch.android.data.THEMES
import com.orbitwatch.android.engine.Screens
import com.orbitwatch.android.engine.WatchScreen

private fun onWatch(s: WatchState, c: Choice) = s.theme?.let { t -> (t.id == c.id || (t.id.isEmpty() && c.id == THEMES[0].id)) && t.colors == c.look.forWatch } == true

@Composable
private fun status(s: WatchState, c: Choice): String {
    val phone = s.phoneTheme == c
    return when {
        phone && onWatch(s, c) -> stringResource(R.string.theme_both)
        phone -> stringResource(R.string.on_phone)
        onWatch(s, c) -> stringResource(R.string.on_watch)
        else -> ""
    }
}

@Composable
private fun WatchMenu(screen: WatchScreen, look: Look, s: WatchState, width: Dp, chosen: Boolean = false) {
    var picture by remember { mutableStateOf<Bitmap?>(null) }
    val context = LocalContext.current
    val hours24 = DateFormat.is24HourFormat(context)
    val words = remember(LocalConfiguration.current) { context.resources.openRawResource(R.raw.watch).use { it.readBytes() } }
    LaunchedEffect(screen, look.forWatch, s.battery, s.ready, hours24, words) { picture = Screens.picture(screen, words, look.forWatch, s.battery, hours24, s.ready) }
    WatchFrame(width, chosen) {
        picture?.let { Image(it.asImageBitmap(), null, Modifier.fillMaxSize(), contentScale = ContentScale.FillBounds, filterQuality = FilterQuality.Medium) }
    }
}

@Composable
fun ThemesPage(s: WatchState, open: (String) -> Unit) = Page(stringResource(R.string.tab_themes)) {
    LazyVerticalGrid(
        GridCells.Fixed(2), Modifier.weight(1f), contentPadding = PaddingValues(EDGE, 12.dp),
        horizontalArrangement = Arrangement.spacedBy(20.dp), verticalArrangement = Arrangement.spacedBy(24.dp),
    ) {
        items(THEMES, { it.id }) { t ->
            val c = s.themeEdits[t.id] ?: Choice(t.id)
            val words = status(s, c)
            Column(Modifier.fillMaxWidth().clickable { open("theme:" + t.id) }, horizontalAlignment = Alignment.CenterHorizontally) {
                WatchMenu(WatchScreen.DISPLAY, c.look, s, 138.dp, words.isNotEmpty())
                Spacer(Modifier.height(10.dp))
                Text(t.name, style = Words.row, textAlign = TextAlign.Center)
                Text(words, style = Words.small, color = Ink.orange, textAlign = TextAlign.Center)
            }
        }
        if (s.before != null) item("back", { GridItemSpan(maxLineSpan) }) { Back(s) }
    }
}

@Composable
private fun Back(s: WatchState) {
    val b = s.before ?: return
    LinkButton(stringResource(R.string.theme_undo), enabled = s.busy == null && (s.ready || b.watch == null && b.face == null)) { Hub.themeBack() }
}

@Composable
private fun Swatches(label: String, colors: List<Int>, own: Int, chosen: Int, choose: (Int) -> Unit) {
    Text(label, Modifier.padding(top = 20.dp, bottom = 4.dp), style = Words.small, color = Ink.link)
    Row(Modifier.fillMaxWidth(), Arrangement.SpaceBetween) {
        (listOf(own) + colors.filter { it != own }).take(6).forEachIndexed { i, c ->
            Box(
                Modifier.size(48.dp).clip(CircleShape).selectable(c == chosen, role = Role.RadioButton) { choose(c) }.semantics { contentDescription = "$label ${i + 1}" }
                    .then(if (c == chosen) Modifier.border(2.dp, Ink.white, CircleShape) else Modifier),
                Alignment.Center,
            ) { Box(Modifier.size(36.dp).background(Color(c), CircleShape)) }
        }
    }
}

@Composable
fun ThemePage(id: String, s: WatchState, packages: List<Package>, back: () -> Unit) {
    val pack = THEMES.firstOrNull { it.id == id } ?: return LaunchedEffect(id) { back() }
    val c = s.themeEdits[id] ?: Choice(id)
    val face = packages.firstOrNull { it.id == pack.face && !it.app }
    var watch by rememberSaveable { mutableStateOf(true) }
    var phone by rememberSaveable { mutableStateOf(true) }
    val faceOn = face != null && s.face?.let { face.same(it) } == true
    var withFace by rememberSaveable { mutableStateOf(faceOn) }
    val can = s.ready && s.theme != null
    val toWatch = watch && can
    val toFace = withFace && s.ready && face != null
    LaunchedEffect(c, phone) { Ink.tryOn(if (phone) c.look else null) }
    DisposableEffect(Unit) { onDispose { Ink.tryOn(null) } }
    LaunchedEffect(id) { Hub.troubleSeen() }
    Page(pack.name, back) {
        Column(Modifier.fillMaxSize().verticalScroll(rememberScrollState()).padding(bottom = 24.dp)) {
            Row(Modifier.horizontalScroll(rememberScrollState()).padding(horizontal = EDGE, vertical = 12.dp), Arrangement.spacedBy(16.dp)) {
                for (w in listOf(WatchScreen.DISPLAY, WatchScreen.SETTINGS, WatchScreen.APPS)) WatchMenu(w, c.look, s, 150.dp)
                if (face != null) Face(face, face.name, 150.dp, faceInput(s))
            }
            Column(Modifier.padding(horizontal = EDGE)) {
                val own = pack.look
                Swatches(stringResource(R.string.theme_color), ACCENTS, own.accent, c.look.accent) { Hub.editTheme(c.copy(accent = it.takeIf { v -> v != own.accent })) }
                Swatches(stringResource(R.string.theme_second), SECONDS, own.second, c.look.second) { Hub.editTheme(c.copy(second = it.takeIf { v -> v != own.second })) }
                if (c != Choice(id)) LinkButton(stringResource(R.string.theme_reset)) { Hub.editTheme(Choice(id)) }
                Spacer(Modifier.height(16.dp))
                val why = if (!s.ready) stringResource(if (s.paired) R.string.no_link else R.string.no_watch) else ""
                Toggle(stringResource(R.string.theme_watch), toWatch, if (s.ready && !can) stringResource(R.string.theme_unsupported) else why, can) { watch = it }
                Toggle(stringResource(R.string.theme_phone), phone) { phone = it }
                if (face != null) Toggle(stringResource(R.string.theme_face, face.name), toFace, why, s.ready) { withFace = it }
                s.trouble?.let { Text(troubleWords(it), Modifier.padding(vertical = 12.dp), style = Words.small, color = Ink.orange) }
                Spacer(Modifier.height(24.dp))
                val done = (!toWatch || onWatch(s, c)) && (!phone || s.phoneTheme == c) && (!toFace || faceOn)
                BigButton(stringResource(if (done && (toWatch || phone || toFace)) R.string.theme_applied else R.string.apply), !done && s.busy == null) {
                    Hub.applyTheme(c, toWatch && !onWatch(s, c), phone && s.phoneTheme != c, if (toFace && !faceOn) face else null)
                }
                if (s.before != null) Back(s)
            }
        }
    }
}
