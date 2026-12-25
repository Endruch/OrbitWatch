package com.orbitwatch.android

import android.graphics.Color
import android.os.Bundle
import androidx.activity.ComponentActivity
import androidx.activity.SystemBarStyle
import androidx.activity.compose.setContent
import androidx.activity.enableEdgeToEdge
import com.orbitwatch.android.link.WatchService
import com.orbitwatch.android.ui.Main
import com.orbitwatch.android.ui.OrbitTheme

class MainActivity : ComponentActivity() {
    override fun onCreate(saved: Bundle?) {
        super.onCreate(saved)
        enableEdgeToEdge(SystemBarStyle.dark(Color.TRANSPARENT), SystemBarStyle.dark(Color.TRANSPARENT))
        setContent { OrbitTheme { Main() } }
    }

    override fun onStart() {
        super.onStart()
        WatchService.start(this)
    }
}
