package com.orbitwatch.android

import android.app.Application
import android.content.res.Configuration

class App : Application() {
    override fun onCreate() {
        super.onCreate()
        Hub.begin(this)
    }

    override fun onConfigurationChanged(c: Configuration) {
        super.onConfigurationChanged(c)
        Hub.session?.languageChanged()
    }
}
