package hydro.monitor.domain.model

import hydro.monitor.domain.parser.ParseResult
import hydro.monitor.domain.parser.StatusFixtures
import hydro.monitor.domain.parser.StatusJsonParser
import kotlin.test.Test
import kotlin.test.assertEquals
import kotlin.test.assertNotNull
import kotlin.test.assertNull
import kotlin.test.assertTrue

class HydroStatusTest {

    private fun parse(json: String): HydroStatus {
        val result = StatusJsonParser().parse(json)
        assertTrue(result is ParseResult.Success, "expected Success, got $result")
        return (result as ParseResult.Success).value
    }

    @Test
    fun `full payload decodes into the typed model`() {
        val status = parse(StatusFixtures.fullStatusJson)

        assertEquals(1, status.schemaVersion)
        assertEquals("0.1.1", status.firmware)
        assertEquals("0.1.1", status.firmwareVersion)
        assertEquals("0.2.0", status.webVersion)
        assertEquals(136652L, status.uptimeMs)
        assertEquals(1, status.resetReason)

        assertEquals(144584, status.heap?.free)
        assertEquals(128620, status.heap?.minFree)

        assertEquals("read_failed", status.time?.status)
        assertEquals(false, status.time?.reliable)
        assertEquals(240, status.time?.utcOffsetMinutes)
        assertEquals(-4, status.time?.deltaS)
        assertEquals(0, status.time?.currentDeltaS)

        assertEquals("disconnected", status.temperature?.status)
        assertEquals(0, status.temperature?.c10)
        assertEquals("no_presence", status.temperature?.bus)
        assertEquals("pulled_up", status.temperature?.lineState)
        assertEquals(25, status.temperature?.pin)
        assertEquals(3, status.temperature?.resetTries)
        assertEquals("external_pull_up", status.temperature?.lineWiring)
        assertNotNull(status.temperature?.scratchpad)
        assertEquals(247, status.climate?.temperatureC10)
        assertEquals(58.34, status.climate?.humidityPercent)
        assertEquals(true, status.climate?.present)
        assertEquals(7.125, status.waterQuality?.ph?.value)
        assertEquals(1250, status.waterQuality?.tds?.ppm)

        assertEquals(0, status.i2c?.mask)
        assertEquals(true, status.i2c?.critical)
        assertEquals(false, status.i2c?.devices?.heaterPump)

        assertEquals(true, status.loads?.compressor)
        assertEquals(0, status.loads?.pumpPwm)
        assertEquals(false, status.loads?.light)

        assertEquals(1, status.automation?.stage)
        assertEquals("idle", status.automation?.pumpPhase)
        assertEquals(false, status.automation?.calendarUsed)
        assertEquals("off", status.automation?.fanMode)

        assertEquals(false, status.safety?.lowLevelLatched)
        assertEquals(true, status.safety?.pumpAllowed)

        assertEquals(false, status.service?.active)
        assertEquals(false, status.service?.manualWateringAllowed)

        assertEquals(false, status.floats?.minTriggered)
        assertEquals(false, status.floats?.maxTriggered)
        assertEquals(true, status.floats?.minRawHigh)

        assertEquals(true, status.net?.connected)
        assertEquals("192.168.31.180", status.net?.ip)
        assertEquals(-58, status.net?.rssi)

        assertEquals(9L, status.log?.accepted)
        assertEquals(0L, status.web?.truncated)
        assertEquals(false, status.led?.on)

        assertEquals("disabled", status.mqtt?.state)
        assertEquals("hydro", status.mqtt?.deviceId)
        assertEquals("hydro", status.mqtt?.rootTopic)
    }

    @Test
    fun `partial payload with only schema_version decodes`() {
        val status = parse("""{"schema_version": 1}""")
        assertEquals(1, status.schemaVersion)
        assertNull(status.temperature)
        assertNull(status.climate)
        assertNull(status.safety)
        assertNull(status.mqtt)
    }

    @Test
    fun `unknown fields are ignored`() {
        val json = """
            {"schema_version": 1, "firmware": "0.2.0",
             "future_block": {"x": 1},
             "temperature": {"status": "ok", "c10": 196, "future_field": true}}
        """.trimIndent()

        val status = parse(json)
        assertEquals("0.2.0", status.firmware)
        assertEquals(196, status.temperature?.c10)
    }

    @Test
    fun `celsius is null when status is not ok`() {
        assertNull(TemperatureInfo(status = "disconnected", c10 = 196).celsius)
        assertNull(TemperatureInfo(status = "out_of_range", c10 = 196).celsius)
    }

    @Test
    fun `celsius converts tenths when status is ok`() {
        assertEquals(19.6, TemperatureInfo(status = "ok", c10 = 196).celsius!!, 1e-9)
    }

    @Test
    fun `celsius is null without c10`() {
        assertNull(TemperatureInfo(status = "ok", c10 = null).celsius)
    }

    @Test
    fun `celsius handles negative tenths`() {
        assertEquals(-0.5, TemperatureInfo(status = "ok", c10 = -5).celsius!!, 1e-9)
    }
}