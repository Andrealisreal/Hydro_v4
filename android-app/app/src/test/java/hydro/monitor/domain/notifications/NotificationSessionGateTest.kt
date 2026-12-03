package hydro.monitor.domain.notifications

import hydro.monitor.domain.model.Availability
import hydro.monitor.domain.model.HydroEvent
import hydro.monitor.domain.model.HydroStatus
import kotlin.test.Test
import kotlin.test.assertEquals
import kotlin.test.assertTrue

class NotificationSessionGateTest {
    @Test
    fun `first retained status is silent`() {
        val gate = NotificationSessionGate()
        assertTrue(gate.onStatus(HydroStatus(schemaVersion = 1)).isEmpty())
    }

    @Test
    fun `new watering event after first message is notified`() {
        val gate = NotificationSessionGate()
        gate.onAvailability(Availability.ONLINE)
        val notifications = gate.onEvent(
            HydroEvent(
                schemaVersion = 1,
                eventId = 42L,
                deviceId = "hydro-01",
                type = "pump_started",
            ),
        )
        assertEquals(1, notifications.size)
        assertEquals(NotificationChannel.WATERING, notifications.single().channel)
    }

    @Test
    fun `offline after online produces one connection notification`() {
        val gate = NotificationSessionGate()
        gate.onAvailability(Availability.ONLINE)
        gate.onStatus(HydroStatus(schemaVersion = 1))
        val notifications = gate.onAvailability(Availability.OFFLINE)
        assertEquals(1, notifications.size)
        assertEquals(NotificationChannel.CONNECTION, notifications.single().channel)
        assertTrue(gate.onAvailability(Availability.OFFLINE).isEmpty())
    }

    @Test
    fun `retained alarm status establishes baseline without notification`() {
        val gate = NotificationSessionGate()
        val retainedAlarm = HydroStatus(
            schemaVersion = 1,
            safety = hydro.monitor.domain.model.SafetyInfo(lowLevelLatched = true),
        )
        assertTrue(gate.onStatus(retainedAlarm).isEmpty())
        assertTrue(gate.onStatus(HydroStatus(schemaVersion = 1, safety = hydro.monitor.domain.model.SafetyInfo(lowLevelLatched = false))).isEmpty())
    }

    @Test
    fun `reset suppresses first event of the next session`() {
        val gate = NotificationSessionGate()
        gate.onAvailability(Availability.ONLINE)
        gate.onEvent(
            HydroEvent(schemaVersion = 1, eventId = 1L, deviceId = "hydro-01", type = "pump_started"),
        )
        gate.reset()
        val notifications = gate.onEvent(
            HydroEvent(schemaVersion = 1, eventId = 2L, deviceId = "hydro-01", type = "pump_started"),
        )
        assertTrue(notifications.isEmpty())
    }
}