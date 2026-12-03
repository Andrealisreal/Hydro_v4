package hydro.monitor.domain.notifications

import hydro.monitor.domain.model.HydroStatus

/** Alarms tracked from status snapshots. */
enum class AlarmType {
    LOW_LEVEL_LATCHED,
    CRITICAL_I2C,
}

/** One alarm state change detected between two consecutive statuses. */
data class AlarmTransition(
    val alarm: AlarmType,
    val active: Boolean,
)

/**
 * Derives alarm activation/clear transitions from status snapshots so that
 * the notification layer fires exactly once per state change. Missing fields
 * keep the previous value (no flapping on partial payloads).
 */
class AlarmTracker(initialStatus: HydroStatus? = null) {
    private var lowLevelLatched: Boolean = initialStatus?.safety?.lowLevelLatched == true
    private var criticalI2c: Boolean = initialStatus?.i2c?.critical == true

    fun update(status: HydroStatus): List<AlarmTransition> {
        val transitions = mutableListOf<AlarmTransition>()
        val low = status.safety?.lowLevelLatched ?: lowLevelLatched
        if (low != lowLevelLatched) {
            lowLevelLatched = low
            transitions += AlarmTransition(AlarmType.LOW_LEVEL_LATCHED, low)
        }
        val i2c = status.i2c?.critical ?: criticalI2c
        if (i2c != criticalI2c) {
            criticalI2c = i2c
            transitions += AlarmTransition(AlarmType.CRITICAL_I2C, i2c)
        }
        return transitions
    }
}
