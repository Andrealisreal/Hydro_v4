package hydro.monitor.domain.parser

import hydro.monitor.domain.model.EventType
import kotlin.test.Test
import kotlin.test.assertEquals
import kotlin.test.assertTrue

class EventJsonParserTest {

    private val parser = EventJsonParser()

    @Test
    fun `pump_started payload decodes`() {
        val json = """
            {"schema_version": 1, "event_id": 42, "type": "pump_started",
             "uptime_ms": 123456, "device_id": "hydro-01"}
        """.trimIndent()

        val event = (parser.parse(json) as ParseResult.Success).value
        assertEquals(42L, event.eventId)
        assertEquals("hydro-01", event.deviceId)
        assertEquals(EventType.PUMP_STARTED, event.eventType)
        assertEquals(123456L, event.uptimeMs)
    }

    @Test
    fun `pump_blocked payload decodes with reason`() {
        val json = """
            {"schema_version": 1, "event_id": 43, "type": "pump_blocked",
             "uptime_ms": 123900, "device_id": "hydro-01", "reason": "critical_i2c"}
        """.trimIndent()

        val event = (parser.parse(json) as ParseResult.Success).value
        assertEquals(EventType.PUMP_BLOCKED, event.eventType)
        assertEquals("critical_i2c", event.reason)
    }

    @Test
    fun `load event payload decodes date duration and boot id`() {
        val json = """
            {"schema_version":1,"event_id":7,"boot_id":99,"device_id":"hydro-01",
             "type":"heater_off","uptime_ms":5000,"local":"2026-11-27T12:34:56",
             "local_seconds":848999696,"time_reliable":true,"duration_ms":42000}
        """.trimIndent()

        val event = (parser.parse(json) as ParseResult.Success).value
        assertEquals(EventType.HEATER_OFF, event.eventType)
        assertEquals(99L, event.bootId)
        assertEquals("2026-11-27T12:34:56", event.local)
        assertEquals(42000L, event.durationMs)
        assertEquals(true, event.timeReliable)
    }

    @Test
    fun `unknown type and reason are preserved`() {
        val json = """
            {"schema_version": 1, "event_id": 44, "type": "pump_blocked",
             "device_id": "hydro-01", "reason": "brand_new_code"}
        """.trimIndent()

        val event = (parser.parse(json) as ParseResult.Success).value
        assertEquals(EventType.PUMP_BLOCKED, event.eventType)
        assertEquals("brand_new_code", event.reason)
    }

    @Test
    fun `unknown future event type does not fail the parse`() {
        val json = """
            {"schema_version": 1, "event_id": 45, "type": "fan_phase_changed", "device_id": "hydro-01"}
        """.trimIndent()

        val event = (parser.parse(json) as ParseResult.Success).value
        assertEquals(EventType.UNKNOWN, event.eventType)
        assertEquals("fan_phase_changed", event.type)
    }

    @Test
    fun `missing event_id fails`() {
        val json = """{"schema_version": 1, "type": "pump_started", "device_id": "hydro-01"}"""
        assertEquals(ParseFailure.MISSING_EVENT_ID, (parser.parse(json) as ParseResult.Failure).reason)
    }

    @Test
    fun `missing device_id fails`() {
        val json = """{"schema_version": 1, "event_id": 1, "type": "pump_started"}"""
        assertEquals(ParseFailure.MISSING_DEVICE_ID, (parser.parse(json) as ParseResult.Failure).reason)
    }

    @Test
    fun `missing schema_version fails`() {
        val json = """{"event_id": 1, "type": "pump_started", "device_id": "hydro-01"}"""
        assertEquals(ParseFailure.MISSING_SCHEMA_VERSION, (parser.parse(json) as ParseResult.Failure).reason)
    }

    @Test
    fun `unsupported schema_version fails`() {
        val json = """{"schema_version": 3, "event_id": 1, "type": "pump_started", "device_id": "hydro-01"}"""
        assertEquals(ParseFailure.UNSUPPORTED_SCHEMA_VERSION, (parser.parse(json) as ParseResult.Failure).reason)
    }

    @Test
    fun `invalid json fails`() {
        assertEquals(ParseFailure.INVALID_JSON, (parser.parse("[]") as ParseResult.Failure).reason)
    }

    @Test
    fun `event_id of wrong type fails`() {
        val json = """{"schema_version": 1, "event_id": true, "type": "pump_started", "device_id": "hydro-01"}"""
        assertTrue(parser.parse(json) is ParseResult.Failure)
    }

    @Test
    fun `quoted numeric event_id is accepted leniently`() {
        // kotlinx-serialization coerces a quoted number to Long; harmless leniency.
        val json = """{"schema_version": 1, "event_id": "42", "type": "pump_started", "device_id": "hydro-01"}"""
        val event = (parser.parse(json) as ParseResult.Success).value
        assertEquals(42L, event.eventId)
    }
}
