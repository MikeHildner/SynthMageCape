package com.example.caperemote

import androidx.compose.foundation.clickable
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.WindowInsets
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.heightIn
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.safeDrawing
import androidx.compose.foundation.layout.width
import androidx.compose.foundation.layout.windowInsetsPadding
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.verticalScroll
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.OutlinedButton
import androidx.compose.material3.Surface
import androidx.compose.material3.Switch
import androidx.compose.material3.Text
import androidx.compose.material3.darkColorScheme
import androidx.compose.runtime.Composable
import androidx.compose.runtime.collectAsState
import androidx.compose.runtime.getValue
import androidx.compose.runtime.remember
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.unit.dp
import androidx.lifecycle.compose.LifecycleStartEffect

// The screen. This is Compose Multiplatform: the same code draws on Android
// and on iOS. Each platform's own app does little more than call CapeScreen().

/**
 * The app's colours, and the room the system's bars need at the edges.
 * Always dark: this is for a dark stage, and a white screen would glare.
 */
@Composable
fun CapeTheme(content: @Composable () -> Unit) {
    MaterialTheme(colorScheme = darkColorScheme()) {
        Surface(modifier = Modifier.fillMaxSize(), color = MaterialTheme.colorScheme.background) {
            // safeDrawing is the part of the screen clear of the status bar,
            // the navigation bar and any camera cut-out.
            Box(Modifier.windowInsetsPadding(WindowInsets.safeDrawing)) {
                content()
            }
        }
    }
}

/** The whole screen: finds the cape and shows what it says. Call inside [CapeTheme]. */
@Composable
fun CapeScreen() {
    // `remember` keeps one CapeLink for as long as this screen exists.
    val link = remember { CapeLink() }

    // Hold the cape only while the app is on the screen. The cape takes one
    // phone at a time, so an app left connected in a pocket would keep every
    // other phone or tablet out. "Start" is when the app comes to the front;
    // "stop" is when it leaves (another app, the home screen, the screen
    // switched off). Coming back, it finds the cape again in a second or two.
    //
    // Start and stop, not resume and pause: a system dialog over the app,
    // such as the phone's own pairing prompt, pauses the app without stopping
    // it, and the connection has to stay up through that.
    LifecycleStartEffect(link) {
        link.start()
        onStopOrDispose { link.stop() }
    }

    // collectAsState turns the link's flow into Compose state: when the view
    // changes, Compose draws the parts of the screen that read it again.
    val view by link.view.collectAsState()
    CapeContent(
        view = view,
        onChoosePreset = link::choosePreset,
        onChooseBrightness = link::chooseBrightness,
        onSetLights = link::setLights,
    )
}

/**
 * Draws one [CapeView]. It keeps no state of its own: a tap only calls one of
 * the three functions, and the screen changes when the cape says the value
 * has changed.
 */
@Composable
fun CapeContent(
    view: CapeView,
    onChoosePreset: (Int) -> Unit,
    onChooseBrightness: (Int) -> Unit,
    onSetLights: (Boolean) -> Unit,
) {
    Column(
        modifier = Modifier
            .fillMaxSize()
            .verticalScroll(rememberScrollState())
            .padding(20.dp),
        verticalArrangement = Arrangement.spacedBy(20.dp),
    ) {
        Column(verticalArrangement = Arrangement.spacedBy(4.dp)) {
            Text(CapeService.ANNOUNCED_NAME, style = MaterialTheme.typography.headlineSmall)
            Text(
                when (view.step) {
                    LinkStep.Idle -> "Not looking for the cape"
                    LinkStep.Searching -> "Looking for the cape..."
                    LinkStep.Connecting -> "Found it. Connecting..."
                    LinkStep.Connected -> "Connected"
                },
                color = if (view.step == LinkStep.Connected) {
                    MaterialTheme.colorScheme.primary
                } else {
                    MaterialTheme.colorScheme.onSurfaceVariant
                },
            )
            if (view.problem != null) {
                Text(view.problem, color = MaterialTheme.colorScheme.error)
            }
        }

        if (view.step == LinkStep.Connected) {
            Section("Preset") {
                view.presetNames.forEachIndexed { index, name ->
                    val number = index + 1
                    val current = number == view.preset
                    // The whole row is the button: wide, and tall enough for a thumb.
                    Row(
                        modifier = Modifier
                            .fillMaxWidth()
                            .heightIn(min = 48.dp)
                            .clickable { onChoosePreset(number) },
                        verticalAlignment = Alignment.CenterVertically,
                    ) {
                        Text(
                            "$number  $name",
                            fontWeight = if (current) FontWeight.Bold else FontWeight.Normal,
                            color = if (current) {
                                MaterialTheme.colorScheme.primary
                            } else {
                                MaterialTheme.colorScheme.onSurfaceVariant
                            },
                        )
                    }
                }
                if (view.presetNames.isEmpty()) Text("No names read")
            }

            Section("Lights") {
                Row(Modifier.fillMaxWidth(), verticalAlignment = Alignment.CenterVertically) {
                    Text("Lights", modifier = Modifier.width(110.dp), color = MaterialTheme.colorScheme.onSurfaceVariant)
                    Text(
                        when (view.lightsOn) {
                            true -> "on"
                            false -> "off"
                            null -> "not read"
                        },
                        modifier = Modifier.weight(1f),
                    )
                    // The switch shows what the cape says. Flipping it asks the
                    // cape; it moves when the cape has done it.
                    Switch(
                        checked = view.lightsOn == true,
                        onCheckedChange = onSetLights,
                        enabled = view.lightsOn != null,
                    )
                }
                val brightness = view.brightness
                Row(Modifier.fillMaxWidth(), verticalAlignment = Alignment.CenterVertically) {
                    Text("Brightness", modifier = Modifier.width(110.dp), color = MaterialTheme.colorScheme.onSurfaceVariant)
                    Text(
                        brightness?.let { "level ${it.level} of ${it.levels}" } ?: "not read",
                        modifier = Modifier.weight(1f),
                    )
                    // The top level is the cape's own ceiling; the app cannot go past it.
                    OutlinedButton(
                        onClick = { brightness?.let { onChooseBrightness(it.level - 1) } },
                        enabled = brightness != null && brightness.level > 1,
                    ) { Text("Dimmer") }
                    Spacer(Modifier.width(8.dp))
                    OutlinedButton(
                        onClick = { brightness?.let { onChooseBrightness(it.level + 1) } },
                        enabled = brightness != null && brightness.level < brightness.levels,
                    ) { Text("Brighter") }
                }
            }

            Section("Cape") {
                val status = view.status
                if (status == null) {
                    Text("No status read")
                } else {
                    Fact("Keyboard", when (status.keyboardLink) {
                        KeyboardLink.Searching -> "searching"
                        KeyboardLink.Connecting -> "connecting"
                        KeyboardLink.Connected -> "connected"
                        KeyboardLink.Unknown -> "not understood"
                    })
                    Fact("Frames", "${status.framesPerSecond} a second")
                    Fact(
                        "Pairing",
                        if (status.pairingWindowOpen) "window open: change something now to pair" else "window shut",
                    )
                    Fact("Firmware", status.firmwareBuilt)
                    if (view.signal != null) Fact("Signal", "${view.signal} dBm when found")
                    if (status.listVersion != CapeService.LIST_VERSION) {
                        Text(
                            "This cape speaks version ${status.listVersion} of its list of values. " +
                                "This app knows version ${CapeService.LIST_VERSION}, so some of the above may be wrong.",
                            color = MaterialTheme.colorScheme.error,
                        )
                    }
                }
            }
        }
    }
}

@Composable
private fun Section(title: String, content: @Composable () -> Unit) {
    Column(verticalArrangement = Arrangement.spacedBy(6.dp)) {
        Text(title, style = MaterialTheme.typography.titleMedium)
        content()
    }
}

// One line: a name on the left, what it is on the right.
@Composable
private fun Fact(name: String, value: String) {
    Row(Modifier.fillMaxWidth()) {
        Text(name, modifier = Modifier.width(110.dp), color = MaterialTheme.colorScheme.onSurfaceVariant)
        Text(value)
    }
}
