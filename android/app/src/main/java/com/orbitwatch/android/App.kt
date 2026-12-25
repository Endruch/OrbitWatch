package com.orbitwatch.android

import android.app.Application

class App : Application() {
    override fun onCreate() {
        super.onCreate()
        Hub.begin(this)
    }
}
