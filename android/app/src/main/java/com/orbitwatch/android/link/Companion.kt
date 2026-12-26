package com.orbitwatch.android.link

import android.companion.AssociationInfo
import android.companion.AssociationRequest
import android.companion.BluetoothDeviceFilter
import android.companion.CompanionDeviceManager
import android.content.Context
import android.content.IntentSender
import android.content.pm.PackageManager
import android.util.Log

class Companion(private val context: Context) {
    private val manager = if (context.packageManager.hasSystemFeature(PackageManager.FEATURE_COMPANION_DEVICE_SETUP)) context.getSystemService(CompanionDeviceManager::class.java) else null

    val possible get() = manager != null

    private fun mine(address: String) = manager?.myAssociations.orEmpty().filter { it.deviceMacAddress?.toString().equals(address, true) }

    fun joined(address: String?) = address != null && mine(address).isNotEmpty()

    fun join(address: String, ask: (IntentSender) -> Unit, end: () -> Unit) {
        val m = manager ?: return end()
        val request = AssociationRequest.Builder()
            .setDeviceProfile(AssociationRequest.DEVICE_PROFILE_WATCH)
            .setSingleDevice(true)
            .addDeviceFilter(BluetoothDeviceFilter.Builder().setAddress(address).build())
            .build()
        m.associate(request, context.mainExecutor, object : CompanionDeviceManager.Callback() {
            override fun onAssociationPending(i: IntentSender) = ask(i)

            override fun onAssociationCreated(a: AssociationInfo) = end()

            override fun onFailure(why: CharSequence?) {
                Log.w(GattLink.TAG, "not joined as a watch: $why")
                end()
            }
        })
    }

    fun leave(address: String) = mine(address).forEach { manager?.disassociate(it.id) }
}
