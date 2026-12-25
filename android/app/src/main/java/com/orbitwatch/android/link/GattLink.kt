package com.orbitwatch.android.link

import android.annotation.SuppressLint
import android.bluetooth.BluetoothDevice
import android.bluetooth.BluetoothGatt
import android.bluetooth.BluetoothGattCallback
import android.bluetooth.BluetoothGattCharacteristic
import android.bluetooth.BluetoothGattDescriptor
import android.bluetooth.BluetoothManager
import android.bluetooth.BluetoothProfile
import android.bluetooth.BluetoothStatusCodes
import android.content.Context
import android.util.Log
import com.orbitwatch.android.protocol.FRAME_MOST
import com.orbitwatch.android.protocol.FrameLink
import com.orbitwatch.android.protocol.LinkLost
import kotlinx.coroutines.CompletableDeferred
import kotlinx.coroutines.channels.Channel
import kotlinx.coroutines.delay
import kotlinx.coroutines.sync.Mutex
import kotlinx.coroutines.sync.withLock
import kotlinx.coroutines.withTimeoutOrNull
import java.util.UUID

class NotAnOrbitWatch : Exception()

@SuppressLint("MissingPermission")
class GattLink private constructor(private val battery: (Int) -> Unit) : BluetoothGattCallback(), FrameLink {
    companion object {
        const val TAG = "OrbitWatch"
        val SERVICE: UUID = UUID.fromString("0b170001-6f72-4269-8074-776174636831")
        val ASK: UUID = UUID.fromString("0b170002-6f72-4269-8074-776174636831")
        val ANSWER: UUID = UUID.fromString("0b170003-6f72-4269-8074-776174636831")
        val BATTERY_SERVICE: UUID = UUID.fromString("0000180f-0000-1000-8000-00805f9b34fb")
        val BATTERY_LEVEL: UUID = UUID.fromString("00002a19-0000-1000-8000-00805f9b34fb")
        val CCCD: UUID = UUID.fromString("00002902-0000-1000-8000-00805f9b34fb")

        suspend fun open(context: Context, device: BluetoothDevice, direct: Boolean, patience: Long, connected: () -> Unit, battery: (Int) -> Unit): GattLink? {
            val link = GattLink(battery)
            try {
                val here = context.getSystemService(BluetoothManager::class.java)
                    .getConnectedDevices(BluetoothProfile.GATT).any { it.address == device.address }
                link.gatt = device.connectGatt(context, !here && !direct, link, BluetoothDevice.TRANSPORT_LE) ?: throw LinkLost("no gatt")
                if (withTimeoutOrNull(patience) { link.up.await() } == null) {
                    link.close()
                    return null
                }
                connected()
                link.prepare()
                return link
            } catch (e: Throwable) {
                link.close()
                throw e
            }
        }
    }

    private lateinit var gatt: BluetoothGatt
    private lateinit var ask: BluetoothGattCharacteristic
    private val up = CompletableDeferred<Unit>()
    private val one = Mutex()
    private var done: CompletableDeferred<Int>? = null
    private var mtu = 23
    private var first = true
    override val inbox = Channel<ByteArray>(Channel.UNLIMITED)
    override val frame get() = minOf(FRAME_MOST, mtu - 3)

    private suspend fun step(what: String, timeout: Long, start: () -> Boolean): Int = one.withLock {
        val d = CompletableDeferred<Int>()
        done = d
        var tries = 0
        while (!start()) {
            if (d.isCompleted) break
            if (++tries > 100) throw LinkLost("$what did not start")
            delay(10)
        }
        withTimeoutOrNull(timeout) { d.await() } ?: throw LinkLost("$what: no answer")
    }

    private fun finish(status: Int) {
        done?.complete(status)
    }

    private suspend fun prepare() {
        step("mtu", 10_000) { gatt.requestMtu(256) }
        step("services", 30_000) { gatt.discoverServices() }
        if (gatt.getService(SERVICE) == null && forgetServices()) {
            delay(500)
            step("services", 30_000) { gatt.discoverServices() }
        }
        val service = gatt.getService(SERVICE) ?: throw NotAnOrbitWatch()
        ask = service.getCharacteristic(ASK) ?: throw NotAnOrbitWatch()
        val answer = service.getCharacteristic(ANSWER) ?: throw NotAnOrbitWatch()
        val status = subscribe(answer)
        if (status != BluetoothGatt.GATT_SUCCESS) throw LinkLost("subscribe: $status")
        gatt.getService(BATTERY_SERVICE)?.getCharacteristic(BATTERY_LEVEL)?.let {
            subscribe(it)
            step("battery", 10_000) { gatt.readCharacteristic(it) }
        }
        Log.i(TAG, "link ready, mtu $mtu")
    }

    private suspend fun subscribe(c: BluetoothGattCharacteristic): Int {
        gatt.setCharacteristicNotification(c, true)
        val d = c.getDescriptor(CCCD) ?: return BluetoothGatt.GATT_FAILURE
        return step("subscribe", 40_000) {
            gatt.writeDescriptor(d, BluetoothGattDescriptor.ENABLE_NOTIFICATION_VALUE) == BluetoothStatusCodes.SUCCESS
        }
    }

    private fun forgetServices(): Boolean = try {
        BluetoothGatt::class.java.getMethod("refresh").invoke(gatt) == true
    } catch (_: ReflectiveOperationException) {
        false
    }

    override suspend fun send(frame: ByteArray) {
        val type = if (first) BluetoothGattCharacteristic.WRITE_TYPE_DEFAULT else BluetoothGattCharacteristic.WRITE_TYPE_NO_RESPONSE
        val status = step("write", if (first) 40_000 else 5000) { gatt.writeCharacteristic(ask, frame, type) == BluetoothStatusCodes.SUCCESS }
        if (status != BluetoothGatt.GATT_SUCCESS) throw LinkLost("write: $status")
        first = false
    }

    fun close() {
        lost("closed")
        if (::gatt.isInitialized) {
            gatt.disconnect()
            gatt.close()
        }
    }

    private fun lost(why: String) {
        val e = LinkLost(why)
        up.completeExceptionally(e)
        done?.completeExceptionally(e)
        inbox.close()
    }

    override fun onConnectionStateChange(g: BluetoothGatt, status: Int, state: Int) {
        Log.i(TAG, "gatt state $state, status $status")
        if (state == BluetoothProfile.STATE_CONNECTED) up.complete(Unit)
        else if (state == BluetoothProfile.STATE_DISCONNECTED) lost("disconnected, status $status")
    }

    override fun onMtuChanged(g: BluetoothGatt, value: Int, status: Int) {
        if (status == BluetoothGatt.GATT_SUCCESS) mtu = value
        finish(status)
    }

    override fun onServicesDiscovered(g: BluetoothGatt, status: Int) = finish(status)

    override fun onDescriptorWrite(g: BluetoothGatt, d: BluetoothGattDescriptor, status: Int) = finish(status)

    override fun onCharacteristicWrite(g: BluetoothGatt, c: BluetoothGattCharacteristic, status: Int) = finish(status)

    override fun onCharacteristicRead(g: BluetoothGatt, c: BluetoothGattCharacteristic, value: ByteArray, status: Int) {
        if (status == BluetoothGatt.GATT_SUCCESS && c.uuid == BATTERY_LEVEL) level(value)
        finish(status)
    }

    override fun onCharacteristicChanged(g: BluetoothGatt, c: BluetoothGattCharacteristic, value: ByteArray) {
        if (c.uuid == ANSWER) inbox.trySend(value.copyOf())
        else if (c.uuid == BATTERY_LEVEL) level(value)
    }

    private fun level(value: ByteArray) {
        val n = value.firstOrNull()?.toInt() ?: return
        if (n in 1..100) battery(n)
    }
}
