package hydro.monitor.domain.notifications

import hydro.monitor.domain.model.AutomationInfo
import hydro.monitor.domain.model.HydroStatus
import hydro.monitor.domain.model.I2cInfo
import hydro.monitor.domain.model.SafetyInfo
import kotlin.test.Test
import kotlin.test.assertEquals
import kotlin.test.assertTrue

class AlarmTrackerTest {

    private fun status(lowLevel: Boolean? = null, i2cCritical: Boolean? = null): HydroStatus =
        HydroStatus(
            schemaVersion = 1,
            safety = SafetyInfo(lowLevelLatched = lowLevel),
            i2c = I2cInfo(critical = i2cCritical),
        )

    @Test
    fun `low level latch activation produces a transition`() {
        val tracker = AlarmTracker()
        val transitions = tracker.update(status(lowLevel = true))
        assertEquals(1, transitions.size)
        assertEquals(AlarmType.LOW_LEVEL_LATCHED, transitions[0].alarm)
        assertTrue(transitions[0].active)
    }

    @Test
    fun `no transition when nothing changed`() {
        val tracker = AlarmTracker()
        tracker.update(status(lowLevel = false, i2cCritical = false))
        assertEquals(0, tracker.update(status(lowLevel = false, i2cCritical = false)).size)
    }

    @Test
    fun `i2c critical activation and recovery both produce transitions`() {
        val tracker = AlarmTracker()
        val activation = tracker.update(status(i2cCritical = true))
        assertEquals(AlarmType.CRITICAL_I2C, activation[0].alarm)
        assertTrue(activation[0].active)

        val recovery = tracker.update(status(i2cCritical = false))
        assertEquals(AlarmType.CRITICAL_I2C, recovery[0].alarm)
        assertTrue(!recovery[0].active)
    }

    @Test
    fun `missing field keeps previous value without flapping`() {
        val tracker = AlarmTracker()
        tracker.update(status(lowLevel = true))
        // Next snapshot omits the safety block entirely: value must stay latched.
        assertEquals(0, tracker.update(HydroStatus(schemaVersion = 1)).size)
    }

    @Test
    fun `initial status seeds the tracker`() {
        val tracker = AlarmTracker(initialStatus = status(lowLevel = true, i2cCritical = true))
        assertEquals(0, tracker.update(status(lowLevel = true, i2cCritical = true)).size)
        // Only the recovery is a transition, not the current state.
        val transitions = tracker.update(status(lowLevel = true, i2cCritical = false))
        assertEquals(listOf(AlarmType.CRITICAL_I2C), transitions.map { it.alarm })
    }
}