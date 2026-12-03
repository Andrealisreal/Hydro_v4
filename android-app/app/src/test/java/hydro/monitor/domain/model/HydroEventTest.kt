package hydro.monitor.domain.model

import kotlin.test.Test
import kotlin.test.assertEquals

class HydroEventTest {

    @Test
    fun `event type fromWire maps known codes`() {
        assertEquals(EventType.PUMP_STARTED, EventType.fromWire("pump_started"))
        assertEquals(EventType.PUMP_STOPPED, EventType.fromWire("pump_stopped"))
        assertEquals(EventType.PUMP_BLOCKED, EventType.fromWire("pump_blocked"))
        assertEquals(EventType.LIGHT_ON, EventType.fromWire("light_on"))
        assertEquals(EventType.LIGHT_OFF, EventType.fromWire("light_off"))
        assertEquals(EventType.HEATER_ON, EventType.fromWire("heater_on"))
        assertEquals(EventType.HEATER_OFF, EventType.fromWire("heater_off"))
        assertEquals(EventType.COMPRESSOR_ON, EventType.fromWire("compressor_on"))
        assertEquals(EventType.COMPRESSOR_OFF, EventType.fromWire("compressor_off"))
    }

    @Test
    fun `event type fromWire maps unknown to UNKNOWN keeping raw code`() {
        assertEquals(EventType.UNKNOWN, EventType.fromWire("future_event"))
        val event = HydroEvent(
            schemaVersion = 1,
            eventId = 1,
            deviceId = "hydro-01",
            type = "future_event",
        )
        assertEquals(EventType.UNKNOWN, event.eventType)
        assertEquals("future_event", event.type)
    }

    @Test
    fun `block reason fromWire maps all confirmed codes`() {
        assertEquals(BlockReason.LOW_LEVEL_LATCHED, BlockReason.fromWire("low_level_latched"))
        assertEquals(BlockReason.CRITICAL_I2C, BlockReason.fromWire("critical_i2c"))
        assertEquals(BlockReason.TIME_UNRELIABLE, BlockReason.fromWire("time_unreliable"))
        assertEquals(BlockReason.WINDOW_CLOSED, BlockReason.fromWire("window_closed"))
        assertEquals(BlockReason.HOLD_ACTIVE, BlockReason.fromWire("hold_active"))
        assertEquals(BlockReason.PWM_ZERO, BlockReason.fromWire("pwm_zero"))
        assertEquals(BlockReason.STAGE_DURATION_ZERO, BlockReason.fromWire("stage_duration_zero"))
        assertEquals(BlockReason.RELAY_APPLY_FAILED, BlockReason.fromWire("relay_apply_failed"))
    }

    @Test
    fun `block reason fromWire maps unknown to UNKNOWN keeping raw code`() {
        assertEquals(BlockReason.UNKNOWN, BlockReason.fromWire("some_new_reason"))
        val event = HydroEvent(
            schemaVersion = 1,
            eventId = 1,
            deviceId = "hydro-01",
            type = "pump_blocked",
            reason = "some_new_reason",
        )
        assertEquals(BlockReason.UNKNOWN, event.blockReason)
        assertEquals("some_new_reason", event.reason)
    }

    @Test
    fun `availability fromWire maps online and offline`() {
        assertEquals(Availability.ONLINE, Availability.fromWire("online"))
        assertEquals(Availability.OFFLINE, Availability.fromWire("offline"))
        assertEquals(Availability.UNKNOWN, Availability.fromWire("rebooting"))
        assertEquals(Availability.UNKNOWN, Availability.fromWire(""))
    }
}
