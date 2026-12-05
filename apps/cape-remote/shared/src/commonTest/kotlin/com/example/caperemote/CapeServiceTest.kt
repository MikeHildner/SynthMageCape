package com.example.caperemote

import kotlin.test.Test
import kotlin.test.assertEquals
import kotlin.test.assertNull

// Run on the PC with: gradlew :shared:testAndroidHostTest
class CapeServiceTest {

    private fun bytes(vararg values: Int) = ByteArray(values.size) { values[it].toByte() }

    @Test
    fun presetIsOneByteCountedFromOne() {
        assertEquals(3, CapeService.parsePreset(bytes(3)))
        assertNull(CapeService.parsePreset(bytes(0)))
        assertNull(CapeService.parsePreset(bytes()))
        assertNull(CapeService.parsePreset(bytes(1, 2)))
    }

    @Test
    fun whatIsWrittenIsOneByte() {
        assertEquals(listOf<Byte>(3), CapeService.presetToWrite(3).toList())
        assertEquals(listOf<Byte>(5), CapeService.brightnessToWrite(5).toList())
        assertEquals(listOf<Byte>(1), CapeService.lightsToWrite(true).toList())
        assertEquals(listOf<Byte>(0), CapeService.lightsToWrite(false).toList())
    }

    @Test
    fun presetNamesAreOnePerLine() {
        val names = "Roll With The Changes - Test\nDefault\nPurple Rain\nFinale".encodeToByteArray()
        assertEquals(
            listOf("Roll With The Changes - Test", "Default", "Purple Rain", "Finale"),
            CapeService.parsePresetNames(names),
        )
        assertEquals(emptyList(), CapeService.parsePresetNames(bytes()))
    }

    @Test
    fun brightnessIsLevelThenCount() {
        assertEquals(Brightness(level = 3, levels = 5), CapeService.parseBrightness(bytes(3, 5)))
        assertNull(CapeService.parseBrightness(bytes(3)))
        assertNull(CapeService.parseBrightness(bytes(0, 5)))  // levels count from 1
        assertNull(CapeService.parseBrightness(bytes(6, 5)))  // above the top level
    }

    @Test
    fun lightsAreOneOrZero() {
        assertEquals(true, CapeService.parseLights(bytes(1)))
        assertEquals(false, CapeService.parseLights(bytes(0)))
        assertNull(CapeService.parseLights(bytes(2)))
        assertNull(CapeService.parseLights(bytes()))
    }

    @Test
    fun statusIsFiveBytesThenTheBuildTime() {
        // List version 1, keyboard connected, 100 frames a second, window shut.
        val status = CapeService.parseStatus(bytes(1, 2, 100, 0, 0) + "2026-12-05 10:04:02".encodeToByteArray())
        assertEquals(
            CapeStatus(
                listVersion = 1,
                keyboardLink = KeyboardLink.Connected,
                framesPerSecond = 100,
                pairingWindowOpen = false,
                firmwareBuilt = "2026-12-05 10:04:02",
            ),
            status,
        )
    }

    @Test
    fun framesPerSecondIsLowByteThenHighByte() {
        // 300 is 44 + 1 * 256. A byte above 127 must not turn negative.
        assertEquals(300, CapeService.parseStatus(bytes(1, 0, 44, 1, 1))?.framesPerSecond)
        assertEquals(200, CapeService.parseStatus(bytes(1, 0, 200, 0, 1))?.framesPerSecond)
    }

    @Test
    fun statusKnowsThePairingWindowAndTheLink() {
        val status = CapeService.parseStatus(bytes(1, 0, 100, 0, 1))
        assertEquals(KeyboardLink.Searching, status?.keyboardLink)
        assertEquals(true, status?.pairingWindowOpen)
        assertEquals("", status?.firmwareBuilt)
        assertEquals(KeyboardLink.Unknown, CapeService.parseStatus(bytes(1, 9, 100, 0, 0))?.keyboardLink)
    }

    @Test
    fun statusThatIsTooShortIsNotUnderstood() {
        assertNull(CapeService.parseStatus(bytes(1, 2, 100, 0)))
    }
}
