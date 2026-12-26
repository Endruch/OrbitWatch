package com.orbitwatch.android.ui

import android.bluetooth.BluetoothAdapter
import android.content.Intent
import androidx.activity.compose.rememberLauncherForActivityResult
import androidx.activity.result.contract.ActivityResultContracts
import androidx.compose.foundation.Canvas
import androidx.compose.foundation.clickable
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.aspectRatio
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.layout.width
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.res.stringResource
import androidx.compose.ui.text.style.TextAlign
import androidx.compose.ui.unit.dp
import com.orbitwatch.android.Hub
import com.orbitwatch.android.Link
import com.orbitwatch.android.R
import com.orbitwatch.android.WatchState
import com.orbitwatch.android.data.Package
import com.orbitwatch.android.link.WatchService

@Composable
fun WatchPage(s: WatchState, packages: List<Package>, open: (String) -> Unit, faces: () -> Unit) {
    if (!s.paired) return Welcome(open)
    val context = LocalContext.current
    val enable = rememberLauncherForActivityResult(ActivityResultContracts.StartActivityForResult()) {}
    val nearby = rememberLauncherForActivityResult(ActivityResultContracts.RequestMultiplePermissions()) {
        if (WatchService.allowed(context)) Hub.reconnect()
    }
    Page(stringResource(R.string.app_name)) {
        Scrolling {
            Row(Modifier.fillMaxWidth(), verticalAlignment = Alignment.CenterVertically) {
                Canvas(Modifier.size(9.dp)) { drawCircle(if (s.ready) Ink.blue else Ink.orange) }
                Spacer(Modifier.width(9.dp))
                Text(linkWords(s.link), Modifier.weight(1f), style = Words.small)
                Text(
                    when {
                        s.ready -> s.battery?.let { stringResource(R.string.battery, it) }.orEmpty()
                        s.syncedAt > 0 -> stringResource(R.string.updated_at, whenWords(s.syncedAt))
                        else -> ""
                    },
                    style = Words.small,
                )
            }
            Spacer(Modifier.height(24.dp))
            val face = s.face
            if (face != null) Column(Modifier.fillMaxWidth().clickable(onClick = faces), horizontalAlignment = Alignment.CenterHorizontally) {
                Face(packages.firstOrNull { it.same(face) }, face.name, 190.dp, faceInput(s), live = true)
                Text(stringResource(R.string.change_face, face.name), Modifier.padding(vertical = 18.dp), style = Words.row, color = Ink.link)
            }
            if (face != null && packages.any { it.id == face.id && it.styled }) LinkButton(stringResource(R.string.customize)) { open("edit:${face.id}") }
            when (s.link) {
                Link.BLUETOOTH_OFF -> BigButton(stringResource(R.string.turn_on_bluetooth)) { enable.launch(Intent(BluetoothAdapter.ACTION_REQUEST_ENABLE)) }
                Link.NO_PERMISSION -> BigButton(stringResource(R.string.allow)) { nearby.launch(NEARBY) }
                Link.WAITING -> BigButton(stringResource(R.string.reconnect)) { Hub.reconnect() }
                else -> Unit
            }
            val h = s.hello
            if (s.ready && h != null && (h.foreignData || h.safeMode))
                Text(stringResource(if (h.foreignData) R.string.store_foreign else R.string.safe_mode), Modifier.padding(vertical = 12.dp), style = Words.small, color = Ink.orange)
            Spacer(Modifier.height(8.dp))
            Entry(stringResource(R.string.calls), stringResource(if (s.calls.log) R.string.on else R.string.off)) { open("calls") }
            Entry(stringResource(R.string.notes), stringResource(if (s.notes.on) R.string.on else R.string.off)) { open("notes") }
            Entry(stringResource(R.string.time), when (s.timeTaken) {
                true -> stringResource(R.string.time_from_phone)
                false -> stringResource(R.string.time_by_hand)
                null -> ""
            })
            Entry(stringResource(R.string.device), h?.firmware.orEmpty()) { open("device") }
            Entry(stringResource(R.string.app_settings)) { open("settings") }
        }
    }
}

@Composable
private fun Welcome(open: (String) -> Unit) = Column(
    Modifier.fillMaxSize().padding(EDGE), Arrangement.SpaceBetween, Alignment.CenterHorizontally,
) {
    Box(Modifier.weight(1f).fillMaxWidth(), Alignment.Center) {
        Orbits(0f, Modifier.fillMaxWidth(0.95f).aspectRatio(1f))
        BluetoothMark(Modifier.size(56.dp))
    }
    Text(stringResource(R.string.app_name), style = Words.huge.copy(fontSize = Words.huge.fontSize * 0.75f), textAlign = TextAlign.Center)
    Spacer(Modifier.height(32.dp))
    BigButton(stringResource(R.string.connect_watch)) { open("pair") }
    LinkButton(stringResource(R.string.app_settings)) { open("settings") }
}

@Composable
fun linkWords(l: Link) = stringResource(
    when (l) {
        Link.NONE -> R.string.no_watch
        Link.NO_PERMISSION -> R.string.no_permission
        Link.BLUETOOTH_OFF -> R.string.bluetooth_off
        Link.WAITING -> R.string.no_link
        Link.CONNECTING -> R.string.connecting
        Link.READY -> R.string.connected
        Link.INCOMPATIBLE -> R.string.incompatible
    }
)
