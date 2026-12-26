package com.orbitwatch.android.ui

import android.Manifest.permission
import android.annotation.SuppressLint
import android.app.LocaleConfig
import android.app.LocaleManager
import android.content.ActivityNotFoundException
import android.content.Context
import android.content.Intent
import android.content.pm.PackageManager.PERMISSION_GRANTED
import android.net.Uri
import android.os.LocaleList
import android.os.PowerManager
import android.provider.Settings
import android.text.format.DateFormat
import android.text.format.DateUtils
import android.text.format.Formatter
import androidx.activity.compose.rememberLauncherForActivityResult
import androidx.activity.result.contract.ActivityResultContracts
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.aspectRatio
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.padding
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableIntStateOf
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.platform.LocalConfiguration
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.res.stringResource
import androidx.compose.ui.text.style.TextAlign
import androidx.compose.ui.unit.dp
import androidx.lifecycle.Lifecycle
import androidx.lifecycle.compose.LifecycleEventEffect
import com.orbitwatch.android.BuildConfig
import com.orbitwatch.android.Hub
import com.orbitwatch.android.data.Package
import com.orbitwatch.android.Phase
import com.orbitwatch.android.R
import com.orbitwatch.android.Transfer
import com.orbitwatch.android.Trouble
import com.orbitwatch.android.WatchState
import com.orbitwatch.android.phone.Ringer
import com.orbitwatch.android.phone.Talks
import com.orbitwatch.android.protocol.Cover
import com.orbitwatch.android.protocol.Kind
import com.orbitwatch.android.protocol.Status
import java.util.Locale

fun has(c: Context, what: String) = c.checkSelfPermission(what) == PERMISSION_GRANTED

fun bytes(c: Context, n: Long): String = Formatter.formatShortFileSize(c, n)

@Composable
fun whenWords(at: Long): String {
    val c = LocalContext.current
    return if (DateUtils.isToday(at)) DateFormat.getTimeFormat(c).format(at)
    else DateUtils.formatDateTime(c, at, DateUtils.FORMAT_SHOW_DATE or DateUtils.FORMAT_SHOW_TIME or DateUtils.FORMAT_ABBREV_MONTH)
}

@Composable
fun troubleWords(t: Trouble): String = when (t) {
    Trouble.Lost -> stringResource(R.string.error_lost)
    is Trouble.Refused -> when (t.status) {
        Status.NO_STORE -> stringResource(R.string.error_store)
        Status.NO_SPACE -> stringResource(R.string.error_space)
        Status.TOO_BIG -> stringResource(R.string.error_big)
        Status.BAD_SUM -> stringResource(R.string.error_sum)
        Status.BAD_PACKAGE -> stringResource(R.string.error_package, t.reason)
        Status.NOT_FOUND -> stringResource(R.string.error_not_found)
        Status.FLASH -> stringResource(R.string.error_flash)
        Status.FULL -> stringResource(R.string.error_full)
        else -> stringResource(R.string.error_other, t.status)
    }
}

@Composable
fun TransferPage(t: Transfer, s: WatchState) {
    val total = t.pack.bytes.size
    val part = if (t.phase == Phase.DONE) 1f else t.sent.toFloat() / total
    Page(stringResource(R.string.transfer)) {
        Column(Modifier.fillMaxSize().padding(EDGE), Arrangement.SpaceBetween, Alignment.CenterHorizontally) {
            Box(Modifier.weight(1f).fillMaxWidth(), Alignment.Center) {
                Progress(part, Modifier.fillMaxWidth().aspectRatio(1f))
                when (t.pack.kind) {
                    Kind.APP -> AppIcon(t.pack, t.pack.name, faceInput(s), 112.dp)
                    Kind.THEME -> ThemeCover(t.pack, t.pack.name, s, 150.dp)
                    Kind.FACE -> Face(t.pack, t.pack.name, 150.dp, faceInput(s))
                }
            }
            Text(if (t.phase == Phase.DONE || t.phase == Phase.FAILED) t.pack.name else "${(part * 100).toInt()}%", style = Words.title)
            Spacer(Modifier.height(8.dp))
            Text(
                stringResource(
                    when (t.phase) {
                        Phase.WAITING -> R.string.transfer_waiting
                        Phase.SENDING -> R.string.transfer_sending
                        Phase.CHECKING -> R.string.transfer_checking
                        Phase.DONE -> R.string.transfer_done
                        Phase.FAILED -> R.string.transfer_failed
                    }
                ),
                style = Words.row, color = if (t.phase == Phase.FAILED) Ink.orange else Ink.link,
            )
            Text(t.trouble?.let { troubleWords(it) }.orEmpty(), Modifier.padding(top = 8.dp, bottom = 24.dp), style = Words.small, textAlign = TextAlign.Center)
            when (t.phase) {
                Phase.DONE -> BigButton(stringResource(R.string.done)) { Hub.closeTransfer() }
                Phase.FAILED -> {
                    BigButton(stringResource(R.string.retry)) { Hub.retry() }
                    LinkButton(stringResource(R.string.cancel)) { Hub.closeTransfer() }
                }
                else -> LinkButton(stringResource(R.string.cancel), enabled = t.phase != Phase.CHECKING) { Hub.closeTransfer() }
            }
        }
    }
}

@Composable
fun CallsPage(s: WatchState, back: () -> Unit) {
    val c = LocalContext.current
    var seen by remember { mutableIntStateOf(0) }
    LifecycleEventEffect(Lifecycle.Event.ON_RESUME) { seen++ }
    val log = remember(seen) { has(c, permission.READ_CALL_LOG) }
    val names = remember(seen) { has(c, permission.READ_CONTACTS) }
    val dial = remember(seen) { Talks.allowed(c) }
    var wanted by remember { mutableStateOf<(() -> Unit)?>(null) }
    val ask = rememberLauncherForActivityResult(ActivityResultContracts.RequestMultiplePermissions()) { given ->
        seen++
        if (given.values.all { it }) wanted?.invoke()
        wanted = null
    }
    fun change(on: Boolean, given: Boolean, what: List<String>, set: () -> Unit) {
        if (!on || given) set() else {
            wanted = set
            ask.launch(what.toTypedArray())
        }
    }
    val covers = remember(seen) { Ringer.allowed(c) }
    val texts = remember(seen) { Ringer.mayText(c) }
    var coverWanted by remember { mutableStateOf<Cover?>(null) }
    val askCover = rememberLauncherForActivityResult(ActivityResultContracts.RequestMultiplePermissions()) {
        seen++
        val cover = coverWanted
        coverWanted = null
        if (cover != null && (!cover.silence || Ringer.allowed(c))) Hub.setCover(cover)
    }
    fun cover(to: Cover) {
        val need = (if (to.silence || to.reply) Ringer.NEEDED else emptyList()) + (if (to.reply) listOf(permission.SEND_SMS) else emptyList())
        val lacking = need.filterNot { has(c, it) }
        if (lacking.isEmpty()) return Hub.setCover(to)
        coverWanted = to
        askCover.launch(lacking.toTypedArray())
    }
    var writing by remember { mutableStateOf(false) }
    val usual = stringResource(R.string.call_reply_default)
    val cover = s.cover ?: Cover(silence = false, reply = false)
    val denied = stringResource(R.string.permission_denied)
    val lacks = (s.calls.log && !log) || (s.calls.names && !names) || (s.calls.dial && !dial) || (s.cover != null && ((cover.silence && !covers) || (cover.reply && !(covers && texts))))
    Page(stringResource(R.string.calls), back) {
        Scrolling {
            Toggle(stringResource(R.string.call_log), s.calls.log, if (s.calls.log && !log) denied else "") { on ->
                change(on, log, listOf(permission.READ_CALL_LOG)) { Hub.setCalls(Hub.state.value.calls.copy(log = on)) }
            }
            Toggle(stringResource(R.string.contact_names), s.calls.names, if (s.calls.names && !names) denied else "", s.calls.log) { on ->
                change(on, names, listOf(permission.READ_CONTACTS)) { Hub.setCalls(Hub.state.value.calls.copy(names = on)) }
            }
            Toggle(stringResource(R.string.dial_from_watch), s.calls.dial, if (s.calls.dial && !dial) denied else "", s.calls.log) { on ->
                change(on, dial, Talks.NEEDED) { Hub.setCalls(Hub.state.value.calls.copy(dial = on)) }
            }
            Toggle(stringResource(R.string.cover_silence), cover.silence, if (cover.silence && !covers) denied else "", s.ready && s.cover != null) { cover(cover.copy(silence = it)) }
            Toggle(stringResource(R.string.call_reply), cover.reply, if (cover.reply && !(covers && texts)) denied else "", s.ready && s.cover != null) { cover(cover.copy(reply = it)) }
            Entry(stringResource(R.string.call_reply_text), s.reply ?: usual) { writing = true }
            if (s.ready && s.callsSent != null) Entry(stringResource(R.string.calls_on_watch), "${s.callsSent}")
            if (lacks) LinkButton(stringResource(R.string.open_settings)) { openApp(c) }
        }
    }
    fun write(words: String?) {
        writing = false
        Hub.setReply(words?.takeIf { it != usual })
    }
    if (writing) PhraseDialog(s.reply ?: usual, stringResource(R.string.call_reply_text), REPLY, if (s.reply != null) stringResource(R.string.default_text) else null, { writing = false }, { write(null) }) { write(it) }
}

private const val REPLY = 300

fun openApp(c: Context) = c.startActivity(Intent(Settings.ACTION_APPLICATION_DETAILS_SETTINGS, Uri.fromParts("package", c.packageName, null)))

@Composable
fun DevicePage(s: WatchState, back: () -> Unit) {
    val c = LocalContext.current
    var asked by remember { mutableStateOf(false) }
    Page(stringResource(R.string.device), back) {
        Scrolling {
            Entry(stringResource(R.string.app_name), linkWords(s.link))
            if (s.ready) s.battery?.let { Entry(stringResource(R.string.battery, it)) }
            s.hello?.let { h ->
                Entry(stringResource(R.string.firmware), h.firmware)
                Entry(stringResource(R.string.engine), "${h.engine}")
                Entry(stringResource(R.string.protocol), "${h.protocol}")
                if (h.ready) Entry(stringResource(R.string.storage), stringResource(R.string.storage_of, bytes(c, h.free), bytes(c, h.total)))
                Entry(stringResource(R.string.tab_faces), stringResource(R.string.storage_of, "${s.faces.size}", "${h.facesMost}"))
                Entry(stringResource(R.string.tab_apps), stringResource(R.string.storage_of, "${s.of(Kind.APP).size}", "${h.appsMost}"))
                if (h.themesMost > 0) Entry(stringResource(R.string.tab_themes), stringResource(R.string.storage_of, "${s.of(Kind.THEME).size}", "${h.themesMost}"))
            }
            Entry(stringResource(R.string.last_sync), if (s.syncedAt > 0) whenWords(s.syncedAt) else stringResource(R.string.never))
            s.trouble?.let { Text(troubleWords(it), Modifier.padding(vertical = 12.dp), style = Words.small, color = Ink.orange) }
            Spacer(Modifier.height(24.dp))
            BigButton(stringResource(R.string.sync_now), s.ready && s.busy == null) { Hub.sync() }
            LinkButton(stringResource(R.string.forget_watch), Ink.orange) { asked = true }
        }
    }
    if (asked) Ask(stringResource(R.string.forget_question), stringResource(R.string.forget_text), stringResource(R.string.forget_watch), { asked = false }) {
        asked = false
        Hub.forget()
        back()
    }
}

private fun nameOf(l: Locale) = l.getDisplayLanguage(l).replaceFirstChar { it.titlecase(l) }

private fun chosenLanguage(c: Context): Locale? = c.getSystemService(LocaleManager::class.java).applicationLocales.get(0)

@Composable
fun LanguagePage(back: () -> Unit) {
    val c = LocalContext.current
    val now = LocalConfiguration.current.let { remember(it) { chosenLanguage(c) } }
    val all = remember { LocaleConfig(c).supportedLocales?.let { l -> List(l.size()) { l[it] } }.orEmpty().sortedBy { nameOf(it) } }
    fun choose(l: Locale?) {
        c.getSystemService(LocaleManager::class.java).applicationLocales = if (l == null) LocaleList.getEmptyLocaleList() else LocaleList(l)
    }
    Page(stringResource(R.string.language), back) {
        Scrolling {
            Choice(stringResource(R.string.language_system), now == null) { choose(null) }
            all.forEach { l -> Choice(nameOf(l), now?.language == l.language) { choose(l) } }
        }
    }
}

@SuppressLint("BatteryLife")
@Composable
fun SettingsPage(packages: List<Package>, back: () -> Unit, language: () -> Unit) {
    val c = LocalContext.current
    var seen by remember { mutableIntStateOf(0) }
    LifecycleEventEffect(Lifecycle.Event.ON_RESUME) { seen++ }
    val free = remember(seen) { c.getSystemService(PowerManager::class.java).isIgnoringBatteryOptimizations(c.packageName) }
    val notes = remember(seen) { has(c, permission.POST_NOTIFICATIONS) }
    val chosen = LocalConfiguration.current.let { remember(seen, it) { chosenLanguage(c) } }
    val own = Uri.fromParts("package", c.packageName, null)
    fun go(vararg i: Intent) {
        for (one in i) try {
            return c.startActivity(one)
        } catch (_: ActivityNotFoundException) {
        }
    }
    Page(stringResource(R.string.app_settings), back) {
        Scrolling {
            Entry(stringResource(R.string.language), chosen?.let { nameOf(it) } ?: stringResource(R.string.language_system), onClick = language)
            Entry(stringResource(R.string.background), stringResource(if (free) R.string.background_allowed else R.string.background_limited)) {
                go(
                    if (free) Intent(Settings.ACTION_IGNORE_BATTERY_OPTIMIZATION_SETTINGS) else Intent(Settings.ACTION_REQUEST_IGNORE_BATTERY_OPTIMIZATIONS, own),
                    Intent(Settings.ACTION_APPLICATION_DETAILS_SETTINGS, own),
                )
            }
            Entry(stringResource(R.string.notifications), stringResource(if (notes) R.string.on else R.string.off)) {
                go(Intent(Settings.ACTION_APP_NOTIFICATION_SETTINGS).putExtra(Settings.EXTRA_APP_PACKAGE, c.packageName))
            }
            Entry(stringResource(R.string.bluetooth_settings)) { go(Intent(Settings.ACTION_BLUETOOTH_SETTINGS)) }
            val deleted = packages.count { it.deleted }
            if (deleted > 0) Entry(stringResource(R.string.restore_bundled), "$deleted") { Hub.restoreBundled() }
            Entry(stringResource(R.string.app_version), BuildConfig.VERSION_NAME)
        }
    }
}
