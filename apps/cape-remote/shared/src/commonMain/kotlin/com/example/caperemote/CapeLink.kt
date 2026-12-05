package com.example.caperemote

import com.juul.kable.Characteristic
import com.juul.kable.Peripheral
import com.juul.kable.Scanner
import com.juul.kable.State
import com.juul.kable.WriteType
import com.juul.kable.characteristicOf
import kotlin.coroutines.cancellation.CancellationException
import kotlin.uuid.Uuid
import kotlinx.coroutines.CoroutineScope
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.Job
import kotlinx.coroutines.NonCancellable
import kotlinx.coroutines.SupervisorJob
import kotlinx.coroutines.channels.Channel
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
 * starts again. It also writes: a preset, a brightness level, lights on or off.
 *
 * Reading needs nothing. Writing needs this phone to be paired with the cape
 * (see Remote.h in the firmware). The app does not do the pairing itself:
 * when the cape refuses a write from an unpaired phone, the phone's own system
 * offers to pair, and sends the write again when that is done.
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

    // What the screen has asked to be written. The buttons on the screen only
    // put a request in this queue (a Channel); the connection takes them out
    // one at a time and sends them, so two writes never overlap.
    private class Request(val value: Characteristic, val bytes: ByteArray)
    private val requests = Channel<Request>(Channel.BUFFERED)

    // True while a write has been sent and the cape has not answered yet.
    private val writeUnanswered = MutableStateFlow(false)

    /** Asks the cape for a preset, by number from 1. */
    fun choosePreset(number: Int) = ask(presetValue, CapeService.presetToWrite(number))

    /** Asks the cape for a brightness level, from 1 for the dimmest. The cape keeps to its ceiling. */
    fun chooseBrightness(level: Int) = ask(brightnessValue, CapeService.brightnessToWrite(level))

    /** Asks the cape to switch its lights on or off. */
    fun setLights(on: Boolean) = ask(lightsValue, CapeService.lightsToWrite(on))

    private fun ask(value: Characteristic, bytes: ByteArray) {
        // trySend never waits. If the queue is full the request is dropped,
        // which is the right thing for a button pressed far too often.
        requests.trySend(Request(value, bytes))
    }

    /** Starts looking for the cape, and keeps at it until [stop]. */
    fun start() {
        if (running?.isActive == true) return
        running = scope.launch {
            var problem: String? = null
            while (isActive) {
                try {
                    connectOnce(problem)
                    // The connection ended. If a write was still waiting for
                    // its answer, the likely reason is that the cape hung up
                    // on a phone it would not pair with.
                    problem = if (writeUnanswered.value) NOT_PAIRED else null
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
        writeUnanswered.value = false
        while (requests.tryReceive().isSuccess) {
            // Throw away anything asked for while there was no connection.
        }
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

            // Send what the screen asks for, one request at a time.
            connection.launch {
                for (request in requests) {
                    writeUnanswered.value = true
                    try {
                        // WithResponse: the cape answers each write, so a
                        // refusal comes back here as an exception.
                        cape.write(request.value, request.bytes, WriteType.WithResponse)
                        mutableView.update { it.copy(problem = null) }
                    } catch (stopped: CancellationException) {
                        throw stopped  // the connection went; writeUnanswered stays true
                    } catch (refused: Exception) {
                        mutableView.update { it.copy(problem = NOT_PAIRED) }
                    }
                    writeUnanswered.value = false
                    // No need to change the view here: the cape sends the
                    // value back as a notification, and that is what the
                    // screen shows. The screen shows what is true.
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
        const val NOT_PAIRED =
            "The cape did not take that. If this phone is not paired with the cape: hold buttons one and " +
                "three on the pod for three seconds, then try again while the turquoise light shows."
    }
}
