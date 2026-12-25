package com.orbitwatch.android.link

import android.Manifest.permission.BLUETOOTH_CONNECT
import android.app.ForegroundServiceStartNotAllowedException
import android.app.Notification
import android.app.NotificationChannel
import android.app.NotificationManager
import android.app.PendingIntent
import android.app.Service
import android.bluetooth.BluetoothAdapter
import android.bluetooth.BluetoothManager
import android.content.BroadcastReceiver
import android.content.Context
import android.content.Intent
import android.content.IntentFilter
import android.content.pm.PackageManager.PERMISSION_GRANTED
import android.content.pm.ServiceInfo
import android.content.res.Configuration
import android.database.ContentObserver
import android.os.Handler
import android.os.Looper
import android.provider.CallLog
import android.provider.ContactsContract
import android.util.Log
import com.orbitwatch.android.Hub
import com.orbitwatch.android.Link
import com.orbitwatch.android.MainActivity
import com.orbitwatch.android.R
import com.orbitwatch.android.phone.Calls
import com.orbitwatch.android.phone.Dialer
import com.orbitwatch.android.protocol.LinkLost
import com.orbitwatch.android.protocol.WatchRefused
import kotlinx.coroutines.Job
import kotlinx.coroutines.delay
import kotlinx.coroutines.flow.distinctUntilChanged
import kotlinx.coroutines.flow.map
import kotlinx.coroutines.launch

class WatchService : Service() {
    companion object {
        private const val CHANNEL = "link"
        private const val NOTE = 1
        private const val RESTART = "restart"
        private const val DIRECT_WAIT = 20_000L
        private const val QUIET_WAIT = 30_000L
        private const val QUIET_MOST = 600_000L

        fun allowed(c: Context) = c.checkSelfPermission(BLUETOOTH_CONNECT) == PERMISSION_GRANTED

        fun start(c: Context, action: String? = null) {
            if (Hub.store.address == null) return
            if (!allowed(c)) return Hub.update { it.copy(link = Link.NO_PERMISSION) }
            try {
                c.startForegroundService(Intent(c, WatchService::class.java).setAction(action))
            } catch (e: ForegroundServiceStartNotAllowedException) {
                Log.w(GattLink.TAG, "the service may not start now", e)
            }
        }

        fun restart(c: Context) = start(c, RESTART)

        fun stop(c: Context) {
            c.stopService(Intent(c, WatchService::class.java))
        }
    }

    private lateinit var bluetooth: BluetoothManager
    private lateinit var dialer: Dialer
    private var link: Job? = null
    private var notes: Job? = null
    private var watchingCalls = false
    private var watchingNames = false

    private val changes = object : BroadcastReceiver() {
        override fun onReceive(c: Context, i: Intent) {
            if (i.action == BluetoothAdapter.ACTION_STATE_CHANGED) {
                when (i.getIntExtra(BluetoothAdapter.EXTRA_STATE, -1)) {
                    BluetoothAdapter.STATE_ON -> connect()
                    BluetoothAdapter.STATE_OFF -> {
                        link?.cancel()
                        Hub.update { it.copy(link = Link.BLUETOOTH_OFF, battery = null) }
                    }
                }
            } else Hub.session?.timeChanged()
        }
    }
    private val log = object : ContentObserver(Handler(Looper.getMainLooper())) {
        override fun onChange(self: Boolean) {
            Hub.session?.callsChanged()
        }
    }

    override fun onBind(i: Intent?) = null

    override fun onCreate() {
        super.onCreate()
        bluetooth = getSystemService(BluetoothManager::class.java)
        dialer = Dialer(this)
        getSystemService(NotificationManager::class.java)
            .createNotificationChannel(NotificationChannel(CHANNEL, getString(R.string.channel_link), NotificationManager.IMPORTANCE_LOW))
        registerReceiver(changes, IntentFilter().apply {
            addAction(BluetoothAdapter.ACTION_STATE_CHANGED)
            addAction(Intent.ACTION_TIME_CHANGED)
            addAction(Intent.ACTION_TIMEZONE_CHANGED)
        })
        notes = Hub.scope.launch {
            Hub.state.map { it.link to it.battery }.distinctUntilChanged().collect {
                getSystemService(NotificationManager::class.java).notify(NOTE, note())
            }
        }
        Hub.scope.launch { Hub.state.map { it.calls }.distinctUntilChanged().collect { if (link != null) observe() } }.also { watcher = it }
    }

    private var watcher: Job? = null

    override fun onStartCommand(i: Intent?, flags: Int, id: Int): Int {
        startForeground(NOTE, note(), ServiceInfo.FOREGROUND_SERVICE_TYPE_CONNECTED_DEVICE)
        if (Hub.store.address == null || !allowed(this)) {
            stopSelf()
            return START_NOT_STICKY
        }
        observe()
        if (i?.action == RESTART || link?.isActive != true) connect(i?.action == RESTART)
        return START_STICKY
    }

    override fun onConfigurationChanged(c: Configuration) {
        super.onConfigurationChanged(c)
        if (link != null) getSystemService(NotificationManager::class.java).notify(NOTE, note())
    }

    override fun onDestroy() {
        unregisterReceiver(changes)
        contentResolver.unregisterContentObserver(log)
        link?.cancel()
        notes?.cancel()
        watcher?.cancel()
        super.onDestroy()
    }

    private fun observe() {
        if (!watchingCalls && Calls.allowed(this)) {
            watchingCalls = true
            contentResolver.registerContentObserver(CallLog.Calls.CONTENT_URI, true, log)
        }
        if (!watchingNames && Calls.namesAllowed(this)) {
            watchingNames = true
            contentResolver.registerContentObserver(ContactsContract.Contacts.CONTENT_URI, true, log)
        }
    }

    private fun connect(now: Boolean = false) {
        val before = link
        before?.cancel()
        link = Hub.scope.launch {
            before?.join()
            var pause = 1000L
            var direct = now
            var patience = QUIET_WAIT
            while (true) {
                val address = Hub.store.address ?: return@launch
                val adapter = bluetooth.adapter
                if (adapter?.isEnabled != true) return@launch Hub.update { it.copy(link = Link.BLUETOOTH_OFF, battery = null) }
                Hub.update { it.copy(link = Link.WAITING, battery = null) }
                var gatt: GattLink? = null
                try {
                    gatt = GattLink.open(this@WatchService, adapter.getRemoteDevice(address), direct, if (direct) DIRECT_WAIT else patience, { Hub.update { it.copy(link = Link.CONNECTING) } }) { n ->
                        Hub.update { it.copy(battery = n) }
                    }
                    if (gatt == null) {
                        if (direct) patience = minOf(patience * 2, QUIET_MOST)
                        direct = !direct
                        continue
                    }
                    pause = 1000
                    patience = QUIET_WAIT
                    direct = false
                    Session.run(this@WatchService, gatt, dialer)
                } catch (e: LinkLost) {
                    Log.i(GattLink.TAG, "link: ${e.message}")
                    direct = false
                } catch (e: WatchRefused) {
                    Log.w(GattLink.TAG, "link: ${e.message}")
                } catch (e: NotAnOrbitWatch) {
                    Log.w(GattLink.TAG, "no OrbitWatch service on the device")
                    Hub.update { it.copy(link = Link.INCOMPATIBLE) }
                } finally {
                    gatt?.close()
                }
                delay(pause)
                pause = minOf(pause * 2, 30_000)
            }
        }
    }

    private fun note(): Notification {
        val s = Hub.state.value
        val words = when (s.link) {
            Link.READY -> s.battery?.let { getString(R.string.connected_battery, it) } ?: getString(R.string.connected)
            Link.CONNECTING -> getString(R.string.connecting)
            Link.BLUETOOTH_OFF -> getString(R.string.bluetooth_off)
            Link.INCOMPATIBLE -> getString(R.string.incompatible)
            else -> getString(R.string.no_link)
        }
        val open = PendingIntent.getActivity(this, 0, Intent(this, MainActivity::class.java), PendingIntent.FLAG_IMMUTABLE)
        return Notification.Builder(this, CHANNEL)
            .setSmallIcon(R.drawable.ic_note)
            .setContentTitle(getString(R.string.app_name))
            .setContentText(words)
            .setContentIntent(open)
            .setOngoing(true)
            .build()
    }
}
