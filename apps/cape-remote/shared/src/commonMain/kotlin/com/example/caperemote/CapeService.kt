package com.example.caperemote

// What the cape's own Bluetooth service says, and what its bytes mean.
//
// The cape's side of this is firmware/cape-midi/src/Remote.h and Remote.cpp;
// the table of values at the top of Remote.h is the reference. The two must
// agree. If the list of values there changes, the firmware raises its "list
// version" and this file has to follow.
//
// Nothing here touches Bluetooth: these are plain functions from bytes to
// values, so they can be tested on the PC (see CapeServiceTest).

/** The cape's link to the keyboard, as the status value reports it. */
enum class KeyboardLink { Searching, Connecting, Connected, Unknown }

/** The brightness level, from 1 for the dimmest, and how many levels there are. */
data class Brightness(val level: Int, val levels: Int)

data class CapeStatus(
    /** Which version of the list of values the firmware speaks. This app knows [CapeService.LIST_VERSION]. */
    val listVersion: Int,
    val keyboardLink: KeyboardLink,
    val framesPerSecond: Int,
    /** True while the cape will pair with a new phone (buttons one and three held for three seconds). */
    val pairingWindowOpen: Boolean,
    /** When the firmware was built, as text. */
    val firmwareBuilt: String,
)

object CapeService {
    /** The name the cape announces itself with. */
    const val ANNOUNCED_NAME = "Synth Mage Cape"

    /** The version of the list of values this app was written for. */
    const val LIST_VERSION = 1

    // The identifiers (UUIDs). Made up at random for this project; the same
    // ones are in Remote.cpp.
    const val SERVICE = "6d930000-2d0d-411a-b9f1-bced82b582b5"
    const val PRESET = "6d930001-2d0d-411a-b9f1-bced82b582b5"
    const val PRESET_NAMES = "6d930002-2d0d-411a-b9f1-bced82b582b5"
    const val BRIGHTNESS = "6d930003-2d0d-411a-b9f1-bced82b582b5"
    const val LIGHTS = "6d930004-2d0d-411a-b9f1-bced82b582b5"
    const val STATUS = "6d930005-2d0d-411a-b9f1-bced82b582b5"

    // A Kotlin Byte runs from -128 to 127. The cape's bytes are 0 to 255.
    private fun ByteArray.unsigned(index: Int): Int = this[index].toInt() and 0xFF

    // ---- what to write. Each of the three writable values takes one byte.

    /** To choose a preset: its number, from 1. */
    fun presetToWrite(number: Int): ByteArray = byteArrayOf(number.toByte())

    /** To choose a brightness level: the level, from 1 for the dimmest. */
    fun brightnessToWrite(level: Int): ByteArray = byteArrayOf(level.toByte())

    /** To switch the lights: 1 for on, 0 for off. */
    fun lightsToWrite(on: Boolean): ByteArray = byteArrayOf(if (on) 1 else 0)

    // ---- what is read

    /** One byte: the preset's number, from 1. Null if the bytes make no sense. */
    fun parsePreset(bytes: ByteArray): Int? =
        if (bytes.size == 1 && bytes.unsigned(0) >= 1) bytes.unsigned(0) else null

    /** Text: the presets' names in order, one per line. */
    fun parsePresetNames(bytes: ByteArray): List<String> =
        if (bytes.isEmpty()) emptyList() else bytes.decodeToString().split('\n')

    /** Two bytes: the level, from 1; then how many levels there are. */
    fun parseBrightness(bytes: ByteArray): Brightness? {
        if (bytes.size != 2) return null
        val brightness = Brightness(level = bytes.unsigned(0), levels = bytes.unsigned(1))
        return if (brightness.level in 1..brightness.levels) brightness else null
    }

    /** One byte: 1 for on, 0 for off. */
    fun parseLights(bytes: ByteArray): Boolean? = when {
        bytes.size != 1 -> null
        bytes.unsigned(0) == 1 -> true
        bytes.unsigned(0) == 0 -> false
        else -> null
    }

    /**
     * Five bytes, then text: the list version; the keyboard link (0 searching,
     * 1 connecting, 2 connected); frames a second, low byte then high byte;
     * 1 if the pairing window is open; then when the firmware was built.
     */
    fun parseStatus(bytes: ByteArray): CapeStatus? {
        if (bytes.size < 5) return null
        return CapeStatus(
            listVersion = bytes.unsigned(0),
            keyboardLink = when (bytes.unsigned(1)) {
                0 -> KeyboardLink.Searching
                1 -> KeyboardLink.Connecting
                2 -> KeyboardLink.Connected
                else -> KeyboardLink.Unknown
            },
            framesPerSecond = bytes.unsigned(2) or (bytes.unsigned(3) shl 8),
            pairingWindowOpen = bytes.unsigned(4) == 1,
            firmwareBuilt = bytes.decodeToString(startIndex = 5),
        )
    }
}
