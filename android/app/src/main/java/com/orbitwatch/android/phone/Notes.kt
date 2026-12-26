package com.orbitwatch.android.phone

import android.app.KeyguardManager
import android.app.Notification
import android.app.NotificationManager
import android.app.PendingIntent
import android.app.Person
import android.app.RemoteInput
import android.content.ComponentName
import android.content.Context
import android.content.Intent
import android.content.pm.ApplicationInfo
import android.content.pm.PackageManager
import android.os.Bundle
import android.os.Handler
import android.os.Looper
import android.os.Parcelable
import android.os.SystemClock
import android.service.notification.NotificationListenerService
import android.service.notification.StatusBarNotification
import android.telecom.TelecomManager
import android.util.Log
import com.orbitwatch.android.Hub
import com.orbitwatch.android.R
import com.orbitwatch.android.data.NoteSettings
import com.orbitwatch.android.protocol.Note
import com.orbitwatch.android.protocol.NoteAction
import com.orbitwatch.android.protocol.NoteRequest
import com.orbitwatch.android.protocol.NoteResult
import com.orbitwatch.android.protocol.NotesInfo
import com.orbitwatch.android.protocol.PackedNote
import com.orbitwatch.android.protocol.PackedPhrases
import com.orbitwatch.android.protocol.Script
import com.orbitwatch.android.protocol.idOf
import com.orbitwatch.android.protocol.packed
import com.orbitwatch.android.protocol.packedPhrases
import java.util.TimeZone

class NoteListener : NotificationListenerService() {
    override fun onListenerConnected() = Notes.connected(this)

    override fun onListenerDisconnected() = Notes.disconnected(this)

    override fun onDestroy() {
        Notes.disconnected(this)
        super.onDestroy()
    }

    override fun onNotificationPosted(n: StatusBarNotification, ranks: RankingMap) = Notes.posted(this, n, ranks)

    override fun onNotificationRemoved(n: StatusBarNotification, ranks: RankingMap, reason: Int) = Notes.removed(n)

    override fun onNotificationRankingUpdate(ranks: RankingMap) = Notes.changed()
}

class NotesNow(val notes: List<PackedNote>, val phrases: PackedPhrases, val alerts: Set<Int>, val hushed: Set<Int>)

object Notes {
    private const val TAG = "OrbitWatch"
    private const val FRESH = 120_000L
    private const val FOLDED = 60_000L
    private const val AWAYS = 3
    private const val AWAY_WAIT = 700L
    private const val SUMS = 4
    private const val ACTIONS = 6
    private const val CHAT = 2600

    private class Known(val key: String) {
        val labels = LinkedHashMap<Int, List<String>>()
    }

    private class Button(val label: String, val action: Notification.Action, val reply: Boolean)

    private var listener: NoteListener? = null
    private class Fresh(val at: Long, val hushed: Boolean)

    private val fresh = HashMap<String, Fresh>()
    private var known = HashMap<Int, Known>()
    private var phrases = LinkedHashMap<Int, List<String>>()
    private val answered = object : LinkedHashMap<Long, NoteResult>() {
        override fun removeEldestEntry(e: MutableMap.MutableEntry<Long, NoteResult>) = size > 64
    }

    @Volatile private var folding = false
    private var aways = 0

    val live get() = listener != null

    fun silence(on: Boolean, full: Boolean = false): Boolean {
        val l = listener ?: return false
        l.requestListenerHints(if (on) NotificationListenerService.HINT_HOST_DISABLE_CALL_EFFECTS else 0)
        folding = on
        aways = if (on && (full || l.getSystemService(KeyguardManager::class.java).isKeyguardLocked)) AWAYS else 0
        if (!on) return true
        try {
            l.activeNotifications?.forEach { fold(l, it) }
        } catch (e: RuntimeException) {
            Log.w(TAG, "the call's notification was not put away", e)
        }
        away(l)
        return true
    }

    private fun away(l: NoteListener) {
        if (!folding || aways == 0) return
        aways--
        try {
            l.startActivity(Intent(Intent.ACTION_MAIN).addCategory(Intent.CATEGORY_HOME).addFlags(Intent.FLAG_ACTIVITY_NEW_TASK))
        } catch (e: RuntimeException) {
            Log.w(TAG, "the call was not put away", e)
        }
    }

    private fun fold(l: NoteListener, s: StatusBarNotification): Boolean {
        val dialer = s.isOngoing && s.packageName == l.getSystemService(TelecomManager::class.java).defaultDialerPackage
        val system = s.notification.category == Notification.CATEGORY_CALL && try {
            l.packageManager.getApplicationInfo(s.packageName, 0).flags and ApplicationInfo.FLAG_SYSTEM != 0
        } catch (_: PackageManager.NameNotFoundException) {
            false
        }
        if (dialer || system) l.snoozeNotification(s.key, FOLDED)
        return dialer || system
    }

    fun component(c: Context) = ComponentName(c, NoteListener::class.java)

    fun allowed(c: Context) = c.getSystemService(NotificationManager::class.java).isNotificationListenerAccessGranted(component(c))

    fun connected(l: NoteListener) {
        listener = l
        Players.start(l)
        changed()
    }

    fun disconnected(l: NoteListener) {
        if (listener !== l) return
        listener = null
        Players.stop()
    }

    fun changed() {
        Hub.session?.notesChanged()
    }

    fun posted(l: NoteListener, n: StatusBarNotification, ranks: NotificationListenerService.RankingMap) {
        if (folding && fold(l, n) && aways > 0) Handler(Looper.getMainLooper()).postDelayed({ away(l) }, AWAY_WAIT)
        val rank = NotificationListenerService.Ranking()
        val again = synchronized(this) { known[idOf(n.key)]?.key == n.key }
        val once = again && n.notification.flags and Notification.FLAG_ONLY_ALERT_ONCE != 0
        val set = Hub.store.notes
        val ranked = ranks.getRanking(n.key, rank)
        val still = ranked && !rank.matchesInterruptionFilter()
        val heard = ranked && !quiet(rank) && (!still || set.still)
        synchronized(this) {
            if (heard && !once && !lasting(n)) fresh[n.key] = Fresh(SystemClock.elapsedRealtime(), still && !set.stillBuzz)
        }
        if (n.packageName != l.packageName) changed()
    }

    fun removed(n: StatusBarNotification) {
        synchronized(this) { fresh.remove(n.key) }
        changed()
    }

    private fun quiet(r: NotificationListenerService.Ranking) = r.importance < NotificationManager.IMPORTANCE_DEFAULT || r.isAmbient

    private fun lasting(s: StatusBarNotification): Boolean {
        val n = s.notification
        return s.isOngoing || n.flags and Notification.FLAG_FOREGROUND_SERVICE != 0 || n.extras.containsKey(Notification.EXTRA_MEDIA_SESSION) ||
            n.extras.getInt(Notification.EXTRA_PROGRESS_MAX) > 0 || n.extras.getBoolean(Notification.EXTRA_PROGRESS_INDETERMINATE) ||
            n.category in setOf(Notification.CATEGORY_TRANSPORT, Notification.CATEGORY_SERVICE, Notification.CATEGORY_PROGRESS)
    }

    private fun shownAt(s: StatusBarNotification) = s.notification.`when`.let { if (it in 1..s.postTime) it else s.postTime }

    private fun summary(s: StatusBarNotification) = s.notification.flags and Notification.FLAG_GROUP_SUMMARY != 0

    fun read(c: Context, info: NotesInfo, set: NoteSettings, words: List<String>, pictures: Pictures): NotesNow? {
        val l = listener ?: return null
        val own = packedPhrases(words.map { Script.tidy(it).replace('\n', ' ') }, pictures::ref)
        val all = try {
            l.activeNotifications?.filterNotNull() ?: return null
        } catch (e: RuntimeException) {
            Log.w(TAG, "the notifications were not read", e)
            return null
        }
        val ranks = l.currentRanking ?: return null
        val withChildren = all.filter { !summary(it) }.map { it.groupKey }.toSet()
        val now = SystemClock.elapsedRealtime()
        val seen = mutableMapOf<String, String>()
        fun silent(s: StatusBarNotification) = NotificationListenerService.Ranking().let { ranks.getRanking(s.key, it) && quiet(it) }
        val chosen = all.filter { s ->
            if (s.packageName == c.packageName || (summary(s) && s.groupKey in withChildren)) return@filter false
            val rank = NotificationListenerService.Ranking()
            if (ranks.getRanking(s.key, rank) && (rank.isSuspended || !set.still && rank.suppressedVisualEffects and NotificationManager.Policy.SUPPRESSED_EFFECT_NOTIFICATION_LIST != 0)) return@filter false
            if (lasting(s) && !set.ongoing) return@filter false
            seen[s.packageName] = label(c, s)
            s.packageName !in set.muted
        }.sortedWith(compareBy<StatusBarNotification> { silent(it) }.thenByDescending { shownAt(it) }.thenByDescending { it.postTime })
        Hub.appsSeen(seen)
        val done = ArrayList<Pair<StatusBarNotification, PackedNote>>()
        val held = HashSet<Int>()
        for (s in chosen) {
            if (done.size == info.most) break
            val note = note(c, s, silent(s), words.isNotEmpty(), pictures) ?: continue
            if (held.add(note.id)) done += s to note.packed(info.noteMost, pictures::ref)
        }
        synchronized(this) {
            val before = known
            known = HashMap()
            for ((s, p) in done) {
                val k = before[p.note.id]?.takeIf { it.key == s.key } ?: Known(s.key)
                k.labels.remove(p.item.sum)
                k.labels[p.item.sum] = p.note.actions.map { it.label }
                while (k.labels.size > SUMS) k.labels.remove(k.labels.keys.first())
                known[p.note.id] = k
            }
            phrases.remove(own.item.sum)
            phrases[own.item.sum] = words
            while (phrases.size > SUMS) phrases.remove(phrases.keys.first())
            fresh.values.removeAll { now - it.at > FRESH }
            return NotesNow(done.map { it.second }, own, done.filter { it.first.key in fresh }.map { it.second.note.id }.toSet(), done.filter { fresh[it.first.key]?.hushed == true }.map { it.second.note.id }.toSet())
        }
    }

    fun sent(ids: Set<Int>) = synchronized(this) {
        ids.forEach { id -> known[id]?.let { fresh.remove(it.key) } }
    }

    private fun label(c: Context, s: StatusBarNotification): String {
        val pm = c.packageManager
        return try {
            pm.getApplicationInfo(s.packageName, 0).loadLabel(pm).toString()
        } catch (_: PackageManager.NameNotFoundException) {
            s.notification.extras.getParcelable("android.appInfo", ApplicationInfo::class.java)?.loadLabel(pm)?.toString() ?: s.packageName
        }
    }

    private fun note(c: Context, s: StatusBarNotification, quiet: Boolean, replies: Boolean, pictures: Pictures): Note? {
        val n = s.notification
        val x = n.extras
        fun words(k: String) = x.getCharSequence(k)?.let { Script.tidy(it.toString()) }.orEmpty()
        val chat = chat(c, x)
        val short = words(Notification.EXTRA_TEXT)
        val lines = x.getCharSequenceArray(Notification.EXTRA_TEXT_LINES)?.filterNotNull()?.map { Script.tidy(it.toString()) }?.filter { it.isNotEmpty() }.orEmpty()
        val title = words(Notification.EXTRA_CONVERSATION_TITLE).ifEmpty { words(Notification.EXTRA_TITLE) }.ifEmpty { words(Notification.EXTRA_TITLE_BIG) }
        val text = when {
            chat.isNotEmpty() -> chat.joinToString("\n")
            lines.isNotEmpty() -> lines.joinToString("\n")
            else -> words(Notification.EXTRA_BIG_TEXT).ifEmpty { short }
        }
        val brief = when {
            chat.isNotEmpty() -> chat.last()
            else -> short.ifEmpty { text }
        }
        if (title.isEmpty() && text.isEmpty()) return null
        val at = shownAt(s)
        return Note(
            idOf(s.key), (at + TimeZone.getDefault().getOffset(at)) / 1000, n.color and 0xFFFFFF, pictures.icon(s.packageName), s.isClearable, quiet,
            Script.tidy(label(c, s)), title.replace('\n', ' '), brief.replace('\n', ' '), text, buttons(n, replies).map { NoteAction(it.label, it.reply) },
        )
    }

    private fun chat(c: Context, x: Bundle): List<String> {
        val all = Notification.MessagingStyle.Message.getMessagesFromBundleArray(x.getParcelableArray(Notification.EXTRA_MESSAGES, Parcelable::class.java))
        val group = x.getBoolean(Notification.EXTRA_IS_GROUP_CONVERSATION) || all.mapNotNull { it.senderPerson?.name?.toString() }.toSet().size > 1
        val me = x.getParcelable(Notification.EXTRA_MESSAGING_PERSON, Person::class.java)?.name?.toString()?.ifBlank { null } ?: c.getString(R.string.me)
        val out = ArrayDeque<String>()
        var room = CHAT
        for (m in all.asReversed()) {
            val words = Script.tidy(m.text?.toString().orEmpty())
            if (words.isEmpty()) continue
            val who = m.senderPerson?.name?.toString()?.let { Script.tidy(it) }
            val line = if (who == null) "${Script.tidy(me)}: $words" else if (group) "$who: $words" else words
            room -= line.toByteArray().size + 1
            if (room < 0 && out.isNotEmpty()) break
            out.addFirst(line)
        }
        return out
    }

    private fun buttons(n: Notification, replies: Boolean): List<Button> {
        val own = n.actions.orEmpty().mapNotNull { button(it) }
        val worn = if (own.any { it.reply }) emptyList() else Notification.WearableExtender(n).actions.mapNotNull { button(it) }.filter { it.reply }
        return (worn + own).filter { replies || !it.reply }.take(ACTIONS)
    }

    private fun button(a: Notification.Action): Button? {
        val label = Script.tidy(a.title?.toString().orEmpty()).replace('\n', ' ')
        val run = a.actionIntent
        if (label.isEmpty() || run == null || run.isActivity || a.isContextual) return null
        val inputs = a.remoteInputs.orEmpty()
        if (inputs.isNotEmpty() && inputs.none { it.allowFreeFormInput }) return null
        return Button(label, a, inputs.isNotEmpty())
    }

    fun answer(c: Context, r: NoteRequest): NoteResult = answered.getOrPut(r.request) {
        try {
            perform(c, r)
        } catch (e: PendingIntent.CanceledException) {
            Log.w(TAG, "the button is gone", e)
            NoteResult.GONE
        } catch (e: RuntimeException) {
            Log.w(TAG, "the request failed", e)
            NoteResult.FAILED
        }
    }

    private fun perform(c: Context, r: NoteRequest): NoteResult {
        val l = listener ?: return NoteResult.FAILED
        val k = synchronized(this) { known[r.note] }
        val live = k?.let { l.getActiveNotifications(arrayOf(it.key)).orEmpty().firstOrNull() }
        if (k == null || live == null) return if (r.what == NoteRequest.CLEAR) NoteResult.DONE else NoteResult.GONE
        if (r.what == NoteRequest.CLEAR) return clear(l, k, live, r.sum)
        val words = if (r.what == NoteRequest.REPLY) synchronized(this) { phrases[r.phrases] }?.getOrNull(r.phrase) ?: return NoteResult.GONE else null
        val label = synchronized(this) { k.labels[r.sum] }?.getOrNull(r.action) ?: return NoteResult.GONE
        val all = buttons(live.notification, true)
        val button = all.getOrNull(r.action)?.takeIf { it.label == label } ?: all.singleOrNull { it.label == label } ?: return NoteResult.GONE
        if (button.reply != (words != null)) return NoteResult.GONE
        if (button.action.isAuthenticationRequired && c.getSystemService(KeyguardManager::class.java).isDeviceLocked) return NoteResult.FAILED
        val fill = words?.let { typed(button.action, it) }
        button.action.actionIntent.send(c, 0, fill)
        return NoteResult.DONE
    }

    private fun typed(a: Notification.Action, words: String) = Intent().addFlags(Intent.FLAG_RECEIVER_FOREGROUND).also { i ->
        val inputs = a.remoteInputs.orEmpty()
        val given = Bundle()
        inputs.filter { it.allowFreeFormInput }.forEach { given.putCharSequence(it.resultKey, words) }
        RemoteInput.addResultsToIntent(inputs, i, given)
        RemoteInput.setResultsSource(i, RemoteInput.SOURCE_FREE_FORM_INPUT)
    }

    private fun clear(l: NoteListener, k: Known, s: StatusBarNotification, sum: Int): NoteResult {
        if (!s.isClearable || synchronized(this) { k.labels.keys.lastOrNull() } != sum) return NoteResult.GONE
        l.cancelNotification(s.key)
        if (summary(s)) return NoteResult.DONE
        val group = l.activeNotifications.orEmpty().filterNotNull().filter { it.groupKey == s.groupKey && it.key != s.key }
        if (group.isNotEmpty() && group.all { summary(it) && it.isClearable }) group.forEach { l.cancelNotification(it.key) }
        return NoteResult.DONE
    }
}
