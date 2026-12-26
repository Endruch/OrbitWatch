package com.orbitwatch.android.ui

import androidx.activity.compose.BackHandler
import androidx.compose.foundation.Canvas
import androidx.compose.foundation.background
import androidx.compose.foundation.clickable
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.navigationBarsPadding
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.layout.statusBarsPadding
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableIntStateOf
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.saveable.rememberSaveable
import androidx.compose.runtime.saveable.rememberSaveableStateHolder
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.geometry.CornerRadius
import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.geometry.Size
import androidx.compose.ui.graphics.drawscope.DrawScope
import androidx.compose.ui.graphics.drawscope.Stroke
import androidx.compose.ui.res.stringResource
import androidx.compose.ui.semantics.Role
import androidx.compose.ui.semantics.selected
import androidx.compose.ui.semantics.semantics
import androidx.compose.ui.unit.dp
import androidx.lifecycle.compose.collectAsStateWithLifecycle
import com.orbitwatch.android.Hub
import com.orbitwatch.android.R
import com.orbitwatch.android.protocol.Kind

const val WATCH = 0
const val FACES = 1
const val APPS = 2
const val THEMES_TAB = 3

@Composable
fun Main() {
    val s by Hub.state.collectAsStateWithLifecycle()
    val packages by Hub.library.packages.collectAsStateWithLifecycle()
    var tab by rememberSaveable { mutableIntStateOf(WATCH) }
    var over by rememberSaveable { mutableStateOf(listOf<String>()) }
    val holder = rememberSaveableStateHolder()
    val open = { p: String -> over = over + p }
    val back = { over = over.dropLast(1) }
    BackHandler(over.isNotEmpty() || tab != WATCH) { if (over.isNotEmpty()) back() else tab = WATCH }

    Column(Modifier.fillMaxSize().background(Ink.black).statusBarsPadding()) {
        val page = over.lastOrNull()
        Box(Modifier.weight(1f).then(if (page != null || s.transfer != null) Modifier.navigationBarsPadding() else Modifier)) {
            val transfer = s.transfer
            when {
                transfer != null -> {
                    BackHandler(!transfer.going) { Hub.closeTransfer() }
                    TransferPage(transfer, s)
                }
                page == null -> holder.SaveableStateProvider(tab) {
                    when (tab) {
                        WATCH -> WatchPage(s, packages, open) { tab = FACES }
                        FACES -> LibraryPage(Kind.FACE, s, packages, open)
                        THEMES_TAB -> LibraryPage(Kind.THEME, s, packages, open)
                        else -> LibraryPage(Kind.APP, s, packages, open)
                    }
                }
                page == "pair" -> PairPage(back)
                page == "calls" -> CallsPage(s, back)
                page == "notes" -> NotesPage(s, back, open)
                page == "phrases" -> PhrasesPage(s, back)
                page == "device" -> DevicePage(s, back)
                page == "settings" -> SettingsPage(packages, back) { open("language") }
                page == "language" -> LanguagePage(back)
                page.startsWith("edit:") -> packages.firstOrNull { it.kind == Kind.FACE && it.id == page.substringAfter(':') }?.let { EditorPage(it, s, back) } ?: LaunchedEffect(page) { back() }
                else -> ItemPage(page.substringAfter(':'), Kind.entries.first { page.startsWith(it.page) }, s, packages, open, back)
            }
        }
        if (page == null && s.transfer == null) Row(Modifier.fillMaxWidth().background(Ink.bar).navigationBarsPadding()) {
            Tab(R.string.tab_watch, tab == WATCH, { tab = WATCH }) { on -> watchIcon(on) }
            Tab(R.string.tab_faces, tab == FACES, { tab = FACES }) { on -> facesIcon(on) }
            Tab(R.string.tab_themes, tab == THEMES_TAB, { tab = THEMES_TAB }) { on -> themesIcon(on) }
            Tab(R.string.tab_apps, tab == APPS, { tab = APPS }) { on -> appsIcon(on) }
        }
    }
}

@Composable
private fun androidx.compose.foundation.layout.RowScope.Tab(label: Int, on: Boolean, go: () -> Unit, icon: DrawScope.(Boolean) -> Unit) = Column(
    Modifier.weight(1f).clickable(role = Role.Tab, onClick = go).semantics { selected = on },
    horizontalAlignment = Alignment.CenterHorizontally, verticalArrangement = Arrangement.spacedBy(6.dp),
) {
    Canvas(Modifier.size(56.dp, 3.dp)) { if (on) drawRoundRect(Ink.blue, cornerRadius = CornerRadius(size.height)) }
    Canvas(Modifier.padding(top = 4.dp).size(26.dp)) { icon(on) }
    Text(stringResource(label), Modifier.padding(bottom = 10.dp), maxLines = 1, style = Words.tab, color = if (on) Ink.link else Ink.dim)
}

private fun ink(on: Boolean) = if (on) Ink.white else Ink.dim

private fun DrawScope.watchIcon(on: Boolean) {
    val w = size.width * 0.72f
    drawRoundRect(ink(on), Offset((size.width - w) / 2, 1.dp.toPx()), Size(w, size.height - 2.dp.toPx()), CornerRadius(6.dp.toPx()), Stroke(2.dp.toPx()))
    drawCircle(if (on) Ink.orange else Ink.dim, 3.dp.toPx())
}

private fun DrawScope.facesIcon(on: Boolean) {
    drawCircle(ink(on), size.width / 2 - 2.dp.toPx(), style = Stroke(2.dp.toPx()))
    drawCircle(if (on) Ink.blue else Ink.dim, 3.5.dp.toPx(), Offset(size.width * 0.82f, size.height * 0.2f))
    drawCircle(if (on) Ink.orange else Ink.dim, 3.dp.toPx(), Offset(size.width * 0.36f, size.height * 0.6f))
}

private fun DrawScope.themesIcon(on: Boolean) {
    val w = 2.dp.toPx()
    val r = size.width / 2 - w
    drawCircle(ink(on), r, style = Stroke(w))
    drawArc(if (on) Ink.blue else Ink.dim, 90f, 180f, true, Offset(center.x - r + w * 2, center.y - r + w * 2), Size(2 * r - 4 * w, 2 * r - 4 * w))
    drawCircle(if (on) Ink.orange else Ink.dim, 2.5.dp.toPx(), Offset(center.x + r / 2, center.y))
}

private fun DrawScope.appsIcon(on: Boolean) {
    for (i in 0..3) drawCircle(
        if (on && i == 3) Ink.orange else ink(on), 4.dp.toPx(),
        Offset(size.width * if (i % 2 == 0) 0.25f else 0.75f, size.height * if (i < 2) 0.25f else 0.75f),
    )
}
