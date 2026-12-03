package hydro.monitor.domain.text

import hydro.monitor.domain.model.HydroEvent
import kotlin.test.Test
import kotlin.test.assertEquals
import kotlin.test.assertTrue

class EventTextFormatterTest {
    @Test
    fun `heater off has russian name date and duration`() {
        val event = HydroEvent(
            schemaVersion = 1,
            eventId = 1L,
            deviceId = "hydro-01",
            type = "heater_off",
            local = "2026-11-27T12:34:56",
            timeReliable = true,
            durationMs = 125_000L,
        )

        assertEquals("Нагреватель выключен", EventTextFormatter.title(event))
        assertEquals("27.11.2026 12:34:56", EventTextFormatter.dateTime(event))
        assertEquals("Время работы: 2 мин 5 с", EventTextFormatter.duration(event))
    }

    @Test
    fun `unreliable controller time uses phone receive time`() {
        val event = HydroEvent(
            schemaVersion = 1,
            eventId = 1L,
            deviceId = "hydro-01",
            type = "light_on",
            timeReliable = false,
            receivedAtEpochMs = 1_795_778_096_000L,
        )

        assertTrue(EventTextFormatter.dateTime(event).contains("."))
    }
}