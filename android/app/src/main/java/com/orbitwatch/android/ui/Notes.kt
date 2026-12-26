package com.orbitwatch.android.ui

import android.content.ActivityNotFoundException
import android.content.Context
import android.content.Intent
import android.content.pm.PackageManager
import android.provider.Settings
import androidx.activity.compose.rememberLauncherForActivityResult
import androidx.activity.result.IntentSenderRequest
import androidx.activity.result.contract.ActivityResultContracts
import androidx.compose.foundation.background
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.foundation.text.BasicTextField
import androidx.compose.material3.AlertDialog
import androidx.compose.material3.Text
import androidx.compose.material3.TextButton
import androidx.compose.runtime.Composable
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableIntStateOf
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.graphics.SolidColor
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.res.stringArrayResource
import androidx.compose.ui.res.stringResource
import androidx.compose.ui.semantics.contentDescription
import androidx.compose.ui.semantics.semantics
import androidx.compose.ui.unit.dp
import androidx.lifecycle.Lifecycle
import androidx.lifecycle.compose.LifecycleEventEffect
import com.orbitwatch.android.Hub
import com.orbitwatch.android.R
import com.orbitwatch.android.WatchState
import com.orbitwatch.android.link.Companion
import com.orbitwatch.android.phone.Notes

private const val PHRASES = 12
private const val PHRASE = 80

private fun openAccess(c: Context) {
    val own = Notes.component(c).flattenToString()
    for (i in listOf(
        Intent(Settings.ACTION_NOTIFICATION_LISTENER_DETAIL_SETTINGS).putExtra(Settings.EXTRA_NOTIFICATION_LISTENER_COMPONENT_NAME, own),
        Intent(Settings.ACTION_NOTIFICATION_LISTENER_SETTINGS),
    )) try {
        return c.startActivity(i)
    } catch (_: ActivityNotFoundException) {
    }
}

private fun nameOf(c: Context, app: String, known: String) = try {
    c.packageManager.getApplicationInfo(app, 0).loadLabel(c.packageManager).toString()
} catch (_: PackageManager.NameNotFoundException) {
    known
}

@Composable
fun NotesPage(s: WatchState, back: () -> Unit, open: (String) -> Unit) {
    val c = LocalContext.current
    val companion = remember { Companion(c) }
    var seen by remember { mutableIntStateOf(0) }
    LifecycleEventEffect(Lifecycle.Event.ON_RESUME) {
        seen++
        Notes.changed()
    }
    val given = remember(seen) { Notes.allowed(c) }
    val joined = remember(seen) { companion.joined(Hub.store.address) }
    val apps = remember(s.noteApps, seen) { s.noteApps.map { (app, known) -> app to nameOf(c, app, known) }.sortedBy { it.second.lowercase() } }
    val set = s.notes
    fun access() {
        seen++
        if (!Notes.allowed(c)) openAccess(c)
    }
    val confirm = rememberLauncherForActivityResult(ActivityResultContracts.StartIntentSenderForResult()) { access() }
    fun join() {
        val address = Hub.store.address
        if (address == null || !companion.possible || companion.joined(address)) return access()
        companion.join(address, { confirm.launch(IntentSenderRequest.Builder(it).build()) }) { access() }
    }
    Page(stringResource(R.string.notes), back) {
        Scrolling {
            Toggle(stringResource(R.string.notes_show), set.on, if (set.on && !given) stringResource(R.string.permission_denied) else "") { on ->
                Hub.setNotes(set.copy(on = on))
                if (on) join()
            }
            Entry(stringResource(R.string.notes_access), stringResource(if (given) R.string.on else R.string.off)) { openAccess(c) }
            if (companion.possible && s.paired) Entry(stringResource(R.string.notes_profile), stringResource(if (joined) R.string.on else R.string.off), onClick = if (joined) null else ({ join() }))
            Entry(stringResource(R.string.replies)) { open("phrases") }
            Toggle(stringResource(R.string.notes_ongoing), set.ongoing, enabled = set.on) { Hub.setNotes(set.copy(ongoing = it)) }
            Text(stringResource(R.string.notes_still), Modifier.padding(top = 24.dp, bottom = 4.dp), style = Words.small, color = Ink.link)
            Toggle(stringResource(R.string.notes_still_show), set.still, enabled = set.on) { Hub.setNotes(set.copy(still = it)) }
            Toggle(stringResource(R.string.notes_still_buzz), set.stillBuzz, enabled = set.on && set.still) { Hub.setNotes(set.copy(stillBuzz = it)) }
            if (s.ready && s.notesSent != null) Entry(stringResource(R.string.notes_sent), "${s.notesSent}")
            if (apps.isNotEmpty()) Text(stringResource(R.string.tab_apps), Modifier.padding(top = 24.dp, bottom = 4.dp), style = Words.small, color = Ink.link)
            apps.forEach { (app, name) ->
                Toggle(name, app !in set.muted, enabled = set.on) { on -> Hub.setNotes(set.copy(muted = if (on) set.muted - app else set.muted + app)) }
            }
        }
    }
}

@Composable
fun PhrasesPage(s: WatchState, back: () -> Unit) {
    val all = s.notes.phrases ?: stringArrayResource(R.array.phrases).toList()
    var edited by remember { mutableStateOf<Int?>(null) }
    fun keep(l: List<String>) {
        edited = null
        Hub.setNotes(s.notes.copy(phrases = l))
    }
    Page(stringResource(R.string.replies), back) {
        Scrolling {
            all.forEachIndexed { i, words -> Entry(words) { edited = i } }
            if (all.size < PHRASES) LinkButton(stringResource(R.string.add_element)) { edited = all.size }
        }
    }
    edited?.let { i -> PhraseDialog(all.getOrElse(i) { "" }, stringResource(R.string.reply), PHRASE, if (i < all.size) stringResource(R.string.delete_element) else null, { edited = null }, { keep(all.filterIndexed { k, _ -> k != i }) }) { words -> keep(all.take(i) + words + all.drop(i + 1)) } }
}

@Composable
fun PhraseDialog(before: String, label: String, most: Int, drop: String?, close: () -> Unit, delete: () -> Unit, keep: (String) -> Unit) {
    var typed by remember { mutableStateOf(before) }
    AlertDialog(
        onDismissRequest = close,
        text = {
            BasicTextField(
                typed, { if (it.length <= most) typed = it }, Modifier.fillMaxWidth().semantics { contentDescription = label }, textStyle = Words.row, singleLine = most <= PHRASE, cursorBrush = SolidColor(Ink.blue),
                decorationBox = { Box(Modifier.fillMaxWidth().clip(RoundedCornerShape(12.dp)).background(Ink.line).padding(14.dp)) { it() } },
            )
        },
        confirmButton = { TextButton({ keep(typed.trim()) }, enabled = typed.isNotBlank()) { Text(stringResource(R.string.save), color = if (typed.isBlank()) Ink.dim else Ink.link) } },
        dismissButton = {
            Row {
                if (drop != null) TextButton(delete) { Text(drop, color = Ink.orange) }
                TextButton(close) { Text(stringResource(R.string.cancel), color = Ink.link) }
            }
        },
    )
}
