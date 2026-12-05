package com.example.caperemote.android

import android.os.Bundle
import androidx.activity.ComponentActivity
import androidx.activity.compose.setContent
import androidx.activity.enableEdgeToEdge
import com.example.caperemote.CapeScreen
import com.example.caperemote.CapeTheme

/**
 * An Activity is one screen that Android can start. This app has exactly one,
 * and it does very little: the screen itself is CapeScreen, in the shared
 * module, which the iOS app shows too. What is here is what only Android
 * needs: asking for the Bluetooth permission.
 */
class MainActivity : ComponentActivity() {
    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)

        // Draw behind the status and navigation bars; CapeTheme keeps the
        // content clear of them.
        enableEdgeToEdge()

        setContent {
            CapeTheme {
                BluetoothPermissionGate {
                    CapeScreen()
                }
            }
        }
    }
}
