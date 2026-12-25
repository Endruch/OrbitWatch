package com.orbitwatch.android.ui

import android.widget.Toast
import androidx.activity.compose.rememberLauncherForActivityResult
import androidx.activity.result.contract.ActivityResultContracts
import androidx.compose.foundation.Canvas
import androidx.compose.foundation.clickable
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.PaddingValues
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.lazy.grid.GridCells
import androidx.compose.foundation.lazy.grid.GridItemSpan
import androidx.compose.foundation.lazy.grid.LazyVerticalGrid
import androidx.compose.foundation.lazy.grid.items
import androidx.compose.foundation.shape.CircleShape
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableIntStateOf
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.rememberCoroutineScope
import androidx.compose.runtime.saveable.rememberSaveable
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.graphics.StrokeCap
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.res.stringResource
import androidx.compose.ui.semantics.Role
import androidx.compose.ui.semantics.contentDescription
import androidx.compose.ui.semantics.semantics
import androidx.compose.ui.text.style.TextAlign
import androidx.compose.ui.unit.dp
import androidx.lifecycle.compose.collectAsStateWithLifecycle
import com.orbitwatch.android.Hub
import com.orbitwatch.android.R
import com.orbitwatch.android.WatchState
import com.orbitwatch.android.data.Package
import com.orbitwatch.android.engine.PackageError
import com.orbitwatch.android.protocol.Installed
import kotlinx.coroutines.launch
import java.io.IOException

private class Item(val id: String, val name: String, val pack: Package?, val installed: Installed?)

@Composable
fun LibraryPage(apps: Boolean, s: WatchState, packages: List<Package>, open: (String) -> Unit) {
    var tab by rememberSaveable { mutableIntStateOf(if (s.paired) 0 else 1) }
    val installed = if (apps) s.apps else s.faces
    val list = if (tab == 0) installed.map { i -> Item(i.id, i.name, packages.firstOrNull { it.same(i) }, i) }
    else packages.filter { it.app == apps }.map { p -> Item(p.id, p.name, p, installed.firstOrNull { it.id == p.id }) }
    val kind = if (apps) "app:" else "face:"
    val input = faceInput(s)
    Page(stringResource(if (apps) R.string.tab_apps else R.string.tab_faces), action = { OpenFile(open) }) {
        Tabs(listOf(stringResource(R.string.on_watch), stringResource(R.string.on_phone)), tab) { tab = it }
        LazyVerticalGrid(
            GridCells.Fixed(if (apps) 1 else 2), Modifier.weight(1f), contentPadding = PaddingValues(EDGE, 12.dp),
            horizontalArrangement = Arrangement.spacedBy(20.dp), verticalArrangement = Arrangement.spacedBy(if (apps) 0.dp else 24.dp),
        ) {
            val h = s.hello
            if (tab == 0) item("count", { GridItemSpan(maxLineSpan) }) {
                if (list.isEmpty()) Text(
                    stringResource(if (!s.paired) R.string.no_watch else if (apps) R.string.apps_empty else R.string.faces_empty),
                    Modifier.fillMaxWidth().padding(vertical = 64.dp), style = Words.small, textAlign = TextAlign.Center,
                )
                else if (h != null) Text(stringResource(R.string.installed_of, list.size, if (apps) h.appsMost else h.facesMost), style = Words.small, color = Ink.link)
            }
            items(list, { it.id }) { i ->
                if (apps) Entry(i.name, if (tab == 0) "" else status(i), { AppIcon(i.pack, i.name, input) }) { open(kind + i.id) }
                else Column(Modifier.fillMaxWidth().clickable { open(kind + i.id) }, horizontalAlignment = Alignment.CenterHorizontally) {
                    val shown = i.installed?.shown == true
                    Face(i.pack, i.name, 138.dp, input, chosen = shown)
                    Spacer(Modifier.height(10.dp))
                    Text(i.name, style = Words.row, textAlign = TextAlign.Center)
                    Text(status(i), style = Words.small, color = if (shown) Ink.orange else Ink.dim)
                }
            }
        }
    }
}

@Composable
private fun status(i: Item): String {
    val on = i.installed
    return when {
        on == null -> stringResource(R.string.not_installed)
        on.error.isNotEmpty() -> on.error
        i.pack != null && !i.pack.same(on) -> stringResource(R.string.update_available)
        on.shown && !on.app -> stringResource(R.string.active)
        else -> stringResource(R.string.on_watch)
    }
}

@Composable
private fun OpenFile(open: (String) -> Unit) {
    val scope = rememberCoroutineScope()
    val context = LocalContext.current
    val pick = rememberLauncherForActivityResult(ActivityResultContracts.OpenDocument()) { uri ->
        if (uri != null) scope.launch {
            val words = try {
                val p = Hub.library.import(uri)
                open((if (p.app) "app:" else "face:") + p.id)
                return@launch
            } catch (e: PackageError) {
                context.getString(R.string.error_file, e.reason)
            } catch (_: IOException) {
                context.getString(R.string.error_file_read)
            } catch (_: SecurityException) {
                context.getString(R.string.error_file_read)
            }
            Toast.makeText(context, words, Toast.LENGTH_LONG).show()
        }
    }
    val label = stringResource(R.string.open_file)
    Box(
        Modifier.size(48.dp).clip(CircleShape).clickable(role = Role.Button) { pick.launch(arrayOf("*/*")) }.semantics { contentDescription = label },
        Alignment.Center,
    ) {
        Canvas(Modifier.size(20.dp)) {
            val w = 2.dp.toPx()
            drawLine(Ink.link, Offset(center.x, 0f), Offset(center.x, size.height), w, StrokeCap.Round)
            drawLine(Ink.link, Offset(0f, center.y), Offset(size.width, center.y), w, StrokeCap.Round)
        }
    }
}

@Composable
fun ItemPage(id: String, app: Boolean, s: WatchState, packages: List<Package>, open: (String) -> Unit, back: () -> Unit) {
    val on = s.items.firstOrNull { it.id == id && it.app == app }
    val pack = packages.firstOrNull { it.id == id && it.app == app }
    val name = pack?.name ?: on?.name
    if (name == null) return LaunchedEffect(id) { back() }
    val same = on != null && pack?.same(on) == true
    var asked by remember { mutableStateOf(false) }
    val input = faceInput(s)
    val context = LocalContext.current
    val scope = rememberCoroutineScope()
    val free = s.ready && s.busy == null
    val styles by Hub.styles.collectAsStateWithLifecycle()
    val unsent by Hub.unsent.collectAsStateWithLifecycle()
    Page(name, back) {
        Scrolling {
            Spacer(Modifier.height(16.dp))
            Box(Modifier.fillMaxWidth(), Alignment.Center) {
                val shownPack = if (on != null && !same && pack == null) null else pack
                if (app) AppIcon(shownPack, name, input, 112.dp) else Face(shownPack, name, 220.dp, input, live = true)
            }
            Spacer(Modifier.height(24.dp))
            Entry(stringResource(R.string.on_watch), if (on == null) stringResource(R.string.not_installed) else if (on.shown && !app) stringResource(R.string.active) else "v${on.version}")
            if (pack != null) Entry(stringResource(R.string.on_phone), (if (pack.imported) stringResource(R.string.imported) + " · " else "") + "v${pack.about.version}")
            Entry(stringResource(R.string.size), bytes(context, on?.size ?: pack!!.bytes.size.toLong()))
            if (pack?.styled == true) Entry(stringResource(R.string.style), if (on != null && id in unsent) stringResource(R.string.not_sent) else if (id in styles) stringResource(R.string.customized) else "") { open("edit:$id") }
            on?.error?.takeIf { it.isNotEmpty() }?.let { Text(it, Modifier.padding(vertical = 12.dp), style = Words.small, color = Ink.orange) }
            s.trouble?.let { Text(troubleWords(it), Modifier.padding(vertical = 12.dp), style = Words.small, color = Ink.orange) }
            Spacer(Modifier.height(24.dp))
            if (pack != null && !same) BigButton(
                stringResource(if (on != null) R.string.update_available else if (app) R.string.install else R.string.install_face), s.paired && s.busy == null,
            ) { Hub.install(pack) }
            if (on != null && (app || !on.shown)) {
                if (same || pack == null) BigButton(stringResource(if (app) R.string.open_on_watch else R.string.apply), free) { Hub.use(id) }
                else LinkButton(stringResource(if (app) R.string.open_on_watch else R.string.apply), enabled = free) { Hub.use(id) }
            }
            if (on != null) LinkButton(stringResource(R.string.remove_from_watch), Ink.orange, free) { asked = true }
            if (pack?.styled == true) LinkButton(stringResource(R.string.make_copy)) {
                scope.launch {
                    try {
                        val made = Hub.library.copy(pack, s.items.map { it.id }.toSet())
                        Hub.setStyle(made.id, Hub.styleOf(id))
                        open("face:${made.id}")
                    } catch (e: PackageError) {
                        Toast.makeText(context, e.reason, Toast.LENGTH_LONG).show()
                    } catch (_: IOException) {
                        Toast.makeText(context, R.string.error_file_read, Toast.LENGTH_LONG).show()
                    }
                }
            }
            if (pack?.imported == true) LinkButton(stringResource(R.string.delete_from_phone), Ink.orange) { scope.launch { Hub.library.forget(pack) } }
        }
    }
    LaunchedEffect(id) { Hub.troubleSeen() }
    if (asked) Ask(stringResource(R.string.remove_question, name), if (app) stringResource(R.string.remove_app_data) else "", stringResource(R.string.remove), { asked = false }) {
        asked = false
        Hub.remove(id)
    }
}
