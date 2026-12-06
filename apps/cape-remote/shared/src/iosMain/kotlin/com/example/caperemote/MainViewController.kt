package com.example.caperemote

import androidx.compose.ui.window.ComposeUIViewController

// iosMain holds what only the iOS app needs, and it is very little.
//
// iOS shows screens through objects called view controllers. This function
// wraps the shared Compose screen in one. The Swift side calls it (see
// iosApp/iosApp/ContentView.swift), where Kotlin's top-level functions in this
// file appear under the name MainViewControllerKt.
//
// There is no permission gate here as there is on Android: iOS asks the user
// about Bluetooth by itself the first time the app uses it, with the sentence
// from Info.plist (NSBluetoothAlwaysUsageDescription).
fun MainViewController() = ComposeUIViewController {
    CapeTheme {
        CapeScreen()
    }
}
