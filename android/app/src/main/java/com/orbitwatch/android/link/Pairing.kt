package com.orbitwatch.android.link

import android.annotation.SuppressLint
import android.bluetooth.BluetoothDevice
import android.bluetooth.BluetoothManager
import android.bluetooth.le.ScanCallback
import android.bluetooth.le.ScanResult
import android.bluetooth.le.ScanSettings
import android.content.BroadcastReceiver
import android.content.Context
import android.content.Intent
import android.content.IntentFilter
import kotlinx.coroutines.channels.awaitClose
import kotlinx.coroutines.flow.Flow
import kotlinx.coroutines.flow.callbackFlow
import kotlinx.coroutines.flow.first
import kotlinx.coroutines.withTimeoutOrNull

data class Found(val address: String, val signal: Int)

@SuppressLint("MissingPermission")
class Pairing(private val context: Context) {
    companion object {
        const val NAME = "OrbitWatch"
    }

    private val adapter = context.getSystemService(BluetoothManager::class.java).adapter

    val enabled get() = adapter?.isEnabled == true

    fun bonded(): List<String> = adapter?.bondedDevices.orEmpty().filter { it.name == NAME }.map { it.address }

    fun search(): Flow<List<Found>> = callbackFlow {
        val found = LinkedHashMap<String, Found>()
        val callback = object : ScanCallback() {
            override fun onScanResult(type: Int, r: ScanResult) {
                if ((r.scanRecord?.deviceName ?: r.device.name) != NAME) return
                found[r.device.address] = Found(r.device.address, r.rssi)
                trySend(found.values.sortedByDescending { it.signal })
            }

            override fun onScanFailed(code: Int) {
                close(IllegalStateException("scan failed: $code"))
            }
        }
        val scanner = adapter?.bluetoothLeScanner
        if (scanner == null) {
            close()
        } else {
            scanner.startScan(null, ScanSettings.Builder().setScanMode(ScanSettings.SCAN_MODE_LOW_LATENCY).build(), callback)
        }
        awaitClose { if (enabled) scanner?.stopScan(callback) }
    }

    suspend fun pair(address: String): Boolean {
        val device = adapter?.getRemoteDevice(address) ?: return false
        if (device.bondState == BluetoothDevice.BOND_BONDED) return true
        return withTimeoutOrNull(60_000) {
            callbackFlow {
                val receiver = object : BroadcastReceiver() {
                    override fun onReceive(c: Context, i: Intent) {
                        val d = i.getParcelableExtra(BluetoothDevice.EXTRA_DEVICE, BluetoothDevice::class.java)
                        if (d?.address != address) return
                        when (i.getIntExtra(BluetoothDevice.EXTRA_BOND_STATE, -1)) {
                            BluetoothDevice.BOND_BONDED -> trySend(true)
                            BluetoothDevice.BOND_NONE -> trySend(false)
                        }
                    }
                }
                context.registerReceiver(receiver, IntentFilter(BluetoothDevice.ACTION_BOND_STATE_CHANGED))
                if (device.bondState != BluetoothDevice.BOND_BONDING && !device.createBond()) trySend(false)
                awaitClose { context.unregisterReceiver(receiver) }
            }.first()
        } ?: false
    }
}
