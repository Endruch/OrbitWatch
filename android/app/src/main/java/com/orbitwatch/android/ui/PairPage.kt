package com.orbitwatch.android.ui

import android.Manifest.permission
import android.bluetooth.BluetoothAdapter
import android.content.Intent
import android.provider.Settings
import androidx.activity.compose.rememberLauncherForActivityResult
import androidx.activity.result.contract.ActivityResultContracts
import androidx.compose.animation.core.LinearEasing
import androidx.compose.animation.core.animateFloat
import androidx.compose.animation.core.infiniteRepeatable
import androidx.compose.animation.core.rememberInfiniteTransition
import androidx.compose.animation.core.tween
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.aspectRatio
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableIntStateOf
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.rememberCoroutineScope
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.res.stringResource
import androidx.compose.ui.text.style.TextAlign
import androidx.compose.ui.unit.dp
import androidx.lifecycle.Lifecycle
import androidx.lifecycle.compose.LifecycleEventEffect
import com.orbitwatch.android.Hub
import com.orbitwatch.android.R
import com.orbitwatch.android.link.Found
import com.orbitwatch.android.link.Pairing
import kotlinx.coroutines.launch

val NEARBY = arrayOf(permission.BLUETOOTH_SCAN, permission.BLUETOOTH_CONNECT, permission.POST_NOTIFICATIONS)

@Composable
fun PairPage(back: () -> Unit) {
    val c = LocalContext.current
    val pairing = remember { Pairing(c) }
    val scope = rememberCoroutineScope()
    var seen by remember { mutableIntStateOf(0) }
    LifecycleEventEffect(Lifecycle.Event.ON_RESUME) { seen++ }
    val allowed = remember(seen) { has(c, permission.BLUETOOTH_SCAN) && has(c, permission.BLUETOOTH_CONNECT) }
    val enabled = remember(seen) { pairing.enabled }
    val bonded = remember(seen) { if (allowed) pairing.bonded() else emptyList() }
    var found by remember { mutableStateOf<List<Found>>(emptyList()) }
    var going by remember { mutableStateOf<String?>(null) }
    var failed by remember { mutableStateOf(false) }
    val ask = rememberLauncherForActivityResult(ActivityResultContracts.RequestMultiplePermissions()) { seen++ }
    val enable = rememberLauncherForActivityResult(ActivityResultContracts.StartActivityForResult()) { seen++ }

    LaunchedEffect(Unit) { if (!allowed) ask.launch(NEARBY) }
    LaunchedEffect(allowed, enabled, going) {
        if (!allowed || !enabled || going != null) return@LaunchedEffect
        try {
            pairing.search().collect { l -> found = l.filter { it.address !in bonded } }
        } catch (_: IllegalStateException) {
            failed = true
        }
    }
    fun connect(address: String) {
        if (going != null) return
        going = address
        failed = false
        scope.launch {
            if (pairing.pair(address)) {
                Hub.paired(address)
                back()
            } else {
                failed = true
                going = null
            }
        }
    }

    val searching = allowed && enabled
    val turn by if (searching) rememberInfiniteTransition().animateFloat(0f, 1f, infiniteRepeatable(tween(12_000, easing = LinearEasing)))
    else remember { mutableStateOf(0f) }
    Page(stringResource(R.string.pairing), back) {
        Scrolling {
            Box(Modifier.fillMaxWidth().padding(vertical = 12.dp), Alignment.Center) {
                Orbits(turn, Modifier.fillMaxWidth(0.7f).aspectRatio(1f))
                BluetoothMark(Modifier.size(44.dp))
            }
            when {
                !allowed -> {
                    Text(stringResource(R.string.no_permission), Modifier.fillMaxWidth().padding(vertical = 20.dp), style = Words.row, textAlign = TextAlign.Center)
                    BigButton(stringResource(R.string.allow)) { ask.launch(NEARBY) }
                    LinkButton(stringResource(R.string.open_settings)) {
                        c.startActivity(Intent(Settings.ACTION_APPLICATION_DETAILS_SETTINGS, android.net.Uri.fromParts("package", c.packageName, null)))
                    }
                }
                !enabled -> {
                    Text(stringResource(R.string.bluetooth_off), Modifier.fillMaxWidth().padding(vertical = 20.dp), style = Words.row, textAlign = TextAlign.Center)
                    BigButton(stringResource(R.string.turn_on_bluetooth)) { enable.launch(Intent(BluetoothAdapter.ACTION_REQUEST_ENABLE)) }
                }
                else -> {
                    Text(
                        stringResource(if (going != null) R.string.pair_confirm else R.string.pair_on_watch),
                        Modifier.fillMaxWidth().padding(vertical = 16.dp), style = Words.row, textAlign = TextAlign.Center,
                    )
                    if (failed) Text(stringResource(R.string.pair_failed), Modifier.fillMaxWidth().padding(bottom = 12.dp), style = Words.small, color = Ink.orange, textAlign = TextAlign.Center)
                    if (bonded.isNotEmpty()) Text(stringResource(R.string.pair_paired_already), Modifier.padding(top = 12.dp), style = Words.small, color = Ink.link)
                    bonded.forEach { Entry(Pairing.NAME, it.takeLast(5)) { connect(it) } }
                    Text(stringResource(if (found.isEmpty()) R.string.pair_searching else R.string.pair_nearby), Modifier.padding(top = 20.dp), style = Words.small, color = Ink.link)
                    found.forEach { f ->
                        Entry(Pairing.NAME, stringResource(if (f.signal > -65) R.string.signal_strong else if (f.signal > -82) R.string.signal_medium else R.string.signal_weak)) { connect(f.address) }
                    }
                    Spacer(Modifier.height(16.dp))
                }
            }
        }
    }
}
