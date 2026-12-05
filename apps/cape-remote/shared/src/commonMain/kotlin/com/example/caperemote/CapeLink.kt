package com.example.caperemote

import com.juul.kable.Peripheral
import com.juul.kable.Scanner
import com.juul.kable.State
import com.juul.kable.characteristicOf
import kotlin.coroutines.cancellation.CancellationException
import kotlin.uuid.Uuid
import kotlinx.coroutines.CoroutineScope
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.Job
import kotlinx.coroutines.NonCancellable
import kotlinx.coroutines.SupervisorJob
import kotlinx.coroutines.delay
import kotlinx.coroutines.flow.MutableStateFlow
import kotlinx.coroutines.flow.StateFlow
import kotlinx.coroutines.flow.asStateFlow
import kotlinx.coroutines.flow.first
import kotlinx.coroutines.flow.update
import kotlinx.coroutines.isActive
import kotlinx.coroutines.launch
import kotlinx.coroutines.withContext

/** How far the app has got in reaching the cape. */
enum class LinkStep { Idle, Searching, Connecting, Connected }

/**
 * Everything the screen shows, as one value. A value the app has not read yet
 * is null (or empty). The screen draws whatever this says and nothing else.
 */
data class CapeView(
    val step: LinkStep = LinkStep.Idle,
    /** How strongly the phone heard the cape when it found it, in dBm. Nearer zero is stronger. */
    val signal: Int? = null,
    val preset: Int? = null,
    val presetNames: List<String> = emptyList(),
    val brightness: Brightness? = null,
    val lightsOn: Boolean? = null,
    val status: CapeStatus? = null,
    /** The last thing that went wrong, in whatever words the system gave. */
    val problem: String? = null,
)

/**
 * The connection to the cape. It looks for the cape, connects, reads the five
 * values and then follows them as they change; when the connection goes it
 * starts again. This step only reads. Writing comes next.
 *
 * The Bluetooth itself is Kable's, which is what lets this one file serve
 * Android and iOS.
 */
class CapeLink {
    private val scope = CoroutineScope(SupervisorJob() + Dispatchers.Default)
    private var running: Job? = null

    // A StateFlow holds one current value and tells whoever is collecting it
    // when that value changes. The screen collects this one.
    private val mutableView = MutableStateFlow(CapeView())
    val view: StateFlow<CapeView> = mutableView.asStateFlow()

    private val service = Uuid.parse(CapeService.SERVICE)
    private val presetValue = characteristicOf(service, Uuid.parse(CapeService.PRESET))
    private val presetNamesValue = characteristicOf(service, Uuid.parse(CapeService.PRESET_NAMES))
    private val brightnessValue = characteristicOf(service, Uuid.parse(CapeService.BRIGHTNESS))
    private val lightsValue = characteristicOf(service, Uuid.parse(CapeService.LIGHTS))
    private val statusValue = characteristicOf(service, Uuid.parse(CapeService.STATUS))

    /** Starts looking for the cape, and keeps at it until [stop]. */
    fun start() {
        if (running?.isActive == true) return
        running = scope.launch {
            var problem: String? = null
            while (isActive) {
                try {
                    connectOnce(problem)
                    problem = null  // the connection ended in the ordinary way
                } catch (stopped: CancellationException) {
                    throw stopped  // stop() was called: let the coroutine end
                } catch (failure: Exception) {
                    problem = failure.message ?: failure.toString()
                }
                mutableView.value = CapeView(step = LinkStep.Searching, problem = problem)
                delay(RETRY_AFTER_MS)
            }
        }
    }

    /** Lets go of the cape. */
    fun stop() {
        running?.cancel()
        running = null
        mutableView.value = CapeView()
    }

    // One connection, from looking for the cape to losing it.
    private suspend fun connectOnce(lastProblem: String?) {
        mutableView.value = CapeView(step = LinkStep.Searching, problem = lastProblem)

        // The cape puts its service's identifier in its announcement, so the
        // phone can ask its own Bluetooth chip to report only capes.
        // `first()` takes one announcement and stops the scan.
        val announcement = Scanner {
            filters {
                match { services = listOf(service) }
            }
        }.advertisements.first()

        mutableView.update { it.copy(step = LinkStep.Connecting, signal = announcement.rssi) }
        val cape = Peripheral(announcement)
        try {
            // connect() returns when the connection is up and the phone has
            // learnt which values the cape offers. What it returns is a scope
            // that ends with this connection: anything launched in it stops
            // by itself when the cape goes.
            val connection = cape.connect()

            // Follow the changes first, then read, so that a change between
            // the two is not missed. observe() asks the cape for notifications.
            connection.launch {
                cape.observe(presetValue).collect { bytes ->
                    mutableView.update { it.copy(preset = CapeService.parsePreset(bytes)) }
                }
            }
            connection.launch {
                cape.observe(brightnessValue).collect { bytes ->
                    mutableView.update { it.copy(brightness = CapeService.parseBrightness(bytes)) }
                }
            }
            connection.launch {
                cape.observe(lightsValue).collect { bytes ->
                    mutableView.update { it.copy(lightsOn = CapeService.parseLights(bytes)) }
                }
            }
            connection.launch {
                cape.observe(statusValue).collect { bytes ->
                    mutableView.update { it.copy(status = CapeService.parseStatus(bytes)) }
                }
            }

            val names = CapeService.parsePresetNames(cape.read(presetNamesValue))
            val preset = CapeService.parsePreset(cape.read(presetValue))
            val brightness = CapeService.parseBrightness(cape.read(brightnessValue))
            val lights = CapeService.parseLights(cape.read(lightsValue))
            val status = CapeService.parseStatus(cape.read(statusValue))
            mutableView.update {
                it.copy(
                    step = LinkStep.Connected,
                    presetNames = names,
                    preset = preset,
                    brightness = brightness,
                    lightsOn = lights,
                    status = status,
                )
            }

            // The cape sends the status only when the keyboard link or the
            // pairing window changes. The frame rate in it is kept fresh for
            // whoever reads, so read it now and then.
            connection.launch {
                while (isActive) {
                    delay(STATUS_EVERY_MS)
                    val fresh = CapeService.parseStatus(cape.read(statusValue))
                    mutableView.update { it.copy(status = fresh) }
                }
            }

            // Wait here until the connection is gone.
            cape.state.first { it is State.Disconnected }
        } finally {
            // Whatever happened, let go properly. NonCancellable: this must
            // run to the end even when the reason for being here is stop().
            withContext(NonCancellable) {
                cape.disconnect()
            }
            cape.close()
        }
    }

    private companion object {
        const val RETRY_AFTER_MS = 2000L
        const val STATUS_EVERY_MS = 3000L
    }
}
