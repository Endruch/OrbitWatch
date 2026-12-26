package com.orbitwatch.android.phone

import android.content.Context
import android.media.AudioManager
import android.media.MediaMetadata
import android.media.session.MediaController
import android.media.session.MediaSession
import android.media.session.MediaSessionManager
import android.media.session.PlaybackState
import android.os.Handler
import android.os.Looper
import android.os.SystemClock
import android.util.Log
import android.view.KeyEvent
import com.orbitwatch.android.Hub
import com.orbitwatch.android.protocol.PlayerDo
import com.orbitwatch.android.protocol.PlayerNow
import com.orbitwatch.android.protocol.PlayerRequest
import com.orbitwatch.android.protocol.Script
import com.orbitwatch.android.protocol.idOf

object Players {
    private const val TAG = "OrbitWatch"
    private val LIVE = setOf(
        PlaybackState.STATE_PLAYING, PlaybackState.STATE_PAUSED, PlaybackState.STATE_BUFFERING, PlaybackState.STATE_CONNECTING, PlaybackState.STATE_FAST_FORWARDING,
        PlaybackState.STATE_REWINDING, PlaybackState.STATE_SKIPPING_TO_NEXT, PlaybackState.STATE_SKIPPING_TO_PREVIOUS, PlaybackState.STATE_SKIPPING_TO_QUEUE_ITEM,
    )

    private class Watched(val controller: MediaController, val callback: MediaController.Callback)

    private val main = Handler(Looper.getMainLooper())
    private var manager: MediaSessionManager? = null
    private var watched = emptyList<Watched>()
    private var last: MediaSession.Token? = null
    private val sessions = MediaSessionManager.OnActiveSessionsChangedListener { follow(it.orEmpty()) }

    fun start(l: NoteListener) {
        stop()
        val m = l.getSystemService(MediaSessionManager::class.java)
        try {
            m.addOnActiveSessionsChangedListener(sessions, Notes.component(l), main)
            manager = m
            follow(m.getActiveSessions(Notes.component(l)))
        } catch (e: SecurityException) {
            Log.w(TAG, "the players are not given", e)
        }
    }

    fun stop() {
        manager?.removeOnActiveSessionsChangedListener(sessions)
        manager = null
        follow(emptyList())
    }

    private fun follow(all: List<MediaController>) {
        val kept = watched.filter { w -> all.any { it.sessionToken == w.controller.sessionToken } }
        (watched - kept.toSet()).forEach { it.controller.unregisterCallback(it.callback) }
        watched = all.map { c -> kept.firstOrNull { it.controller.sessionToken == c.sessionToken } ?: watch(c) }
        changed()
    }

    private fun watch(c: MediaController): Watched {
        val callback = object : MediaController.Callback() {
            override fun onPlaybackStateChanged(state: PlaybackState?) = changed()

            override fun onMetadataChanged(metadata: MediaMetadata?) = changed()

            override fun onQueueChanged(queue: MutableList<MediaSession.QueueItem>?) = changed()
        }
        c.registerCallback(callback, main)
        return Watched(c, callback)
    }

    private fun changed() {
        Hub.session?.playerChanged()
    }

    private fun chosen(): MediaController? {
        val live = watched.map { it.controller }.filter { it.playbackState?.state in LIVE && (it.metadata != null || it.playbackState?.isActive == true) }
        val before = live.firstOrNull { it.sessionToken == last }
        val now = before?.takeIf { it.playbackState?.isActive == true } ?: live.firstOrNull { it.playbackState?.isActive == true } ?: before ?: live.firstOrNull()
        last = now?.sessionToken
        return now
    }

    fun now(c: Context): PlayerNow? {
        val player = chosen() ?: return null
        val state = player.playbackState ?: return null
        val about = player.metadata
        fun words(vararg keys: String) = keys.firstNotNullOfOrNull { k -> about?.getText(k)?.toString()?.let(::line)?.ifEmpty { null } }.orEmpty()
        val title = words(MediaMetadata.METADATA_KEY_TITLE, MediaMetadata.METADATA_KEY_DISPLAY_TITLE).ifEmpty { label(c, player.packageName) }
        val artist = words(MediaMetadata.METADATA_KEY_ARTIST, MediaMetadata.METADATA_KEY_ALBUM_ARTIST, MediaMetadata.METADATA_KEY_DISPLAY_SUBTITLE)
        val length = (about?.getLong(MediaMetadata.METADATA_KEY_DURATION) ?: 0).coerceIn(0, Int.MAX_VALUE.toLong())
        val runs = state.isActive
        val speed = if (state.state == PlaybackState.STATE_PLAYING) state.playbackSpeed.coerceIn(0f, 100f) else 0f
        val read = SystemClock.elapsedRealtime()
        val gone = if (speed > 0 && state.lastPositionUpdateTime > 0) ((read - state.lastPositionUpdateTime) * speed).toLong() else 0
        val at = (state.position.coerceAtLeast(0) + gone).coerceIn(0, if (length > 0) length else Int.MAX_VALUE.toLong())
        fun can(action: Long) = state.actions and action != 0L
        return PlayerNow(
            idOf("${player.packageName}\n$title\n$artist\n$length"), runs, can(PlaybackState.ACTION_SKIP_TO_PREVIOUS), can(PlaybackState.ACTION_SKIP_TO_NEXT),
            can(PlaybackState.ACTION_SEEK_TO) && length > 0, at, length, (speed * 100).toInt(), title, artist, next(player, state), read,
        )
    }

    private fun next(player: MediaController, state: PlaybackState): String {
        val queue = player.queue.orEmpty()
        val at = queue.indexOfFirst { it.queueId == state.activeQueueItemId }
        return if (at < 0) "" else queue.getOrNull(at + 1)?.description?.title?.toString()?.let(::line).orEmpty()
    }

    private fun line(s: String) = Script.tidy(s).replace('\n', ' ').trim()

    private fun label(c: Context, name: String) = try {
        c.packageManager.run { getApplicationInfo(name, 0).loadLabel(this) }.toString()
    } catch (_: android.content.pm.PackageManager.NameNotFoundException) {
        ""
    }

    fun act(c: Context, r: PlayerRequest) {
        val player = chosen()
        Log.i(TAG, "the player: ${r.what} from the watch, ${player?.packageName ?: "none"}")
        if (player == null) {
            if (r.what == PlayerDo.PLAY) resume(c)
            return
        }
        val keys = player.transportControls
        when (r.what) {
            PlayerDo.PLAY -> keys.play()
            PlayerDo.PAUSE -> keys.pause()
            PlayerDo.NEXT -> keys.skipToNext()
            PlayerDo.PREVIOUS -> keys.skipToPrevious()
            PlayerDo.SEEK -> if (now(c)?.track == r.track) keys.seekTo(r.at)
        }
    }

    private fun resume(c: Context) {
        val audio = c.getSystemService(AudioManager::class.java)
        audio.dispatchMediaKeyEvent(KeyEvent(KeyEvent.ACTION_DOWN, KeyEvent.KEYCODE_MEDIA_PLAY))
        audio.dispatchMediaKeyEvent(KeyEvent(KeyEvent.ACTION_UP, KeyEvent.KEYCODE_MEDIA_PLAY))
    }
}
