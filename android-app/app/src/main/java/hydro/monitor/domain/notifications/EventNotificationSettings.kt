package hydro.monitor.domain.notifications

import hydro.monitor.domain.model.EventType

/**
 * User preferences for ordinary load-transition notifications.
 *
 * The [enabled] master switch disables all ordinary event notifications. Safety
 * events are deliberately not represented here: they must remain deliverable.
 */
data class EventNotificationSettings(
    val enabled: Boolean = true,
    val pumpStarted: Boolean = true,
    val pumpStopped: Boolean = true,
    val lightOn: Boolean = true,
    val lightOff: Boolean = true,
    val heaterOn: Boolean = true,
    val heaterOff: Boolean = true,
    val compressorOn: Boolean = true,
    val compressorOff: Boolean = true,
) {
    /** Returns whether a user-configurable ordinary event may notify. */
    fun isEnabled(eventType: EventType): Boolean = enabled && when (eventType) {
        EventType.PUMP_STARTED -> pumpStarted
        EventType.PUMP_STOPPED -> pumpStopped
        EventType.LIGHT_ON -> lightOn
        EventType.LIGHT_OFF -> lightOff
        EventType.HEATER_ON -> heaterOn
        EventType.HEATER_OFF -> heaterOff
        EventType.COMPRESSOR_ON -> compressorOn
        EventType.COMPRESSOR_OFF -> compressorOff
        EventType.PUMP_BLOCKED,
        EventType.UNKNOWN,
        -> true
    }

    /** Returns the saved individual switch without applying the master switch. */
    fun isIndividualEnabled(eventType: EventType): Boolean = when (eventType) {
        EventType.PUMP_STARTED -> pumpStarted
        EventType.PUMP_STOPPED -> pumpStopped
        EventType.LIGHT_ON -> lightOn
        EventType.LIGHT_OFF -> lightOff
        EventType.HEATER_ON -> heaterOn
        EventType.HEATER_OFF -> heaterOff
        EventType.COMPRESSOR_ON -> compressorOn
        EventType.COMPRESSOR_OFF -> compressorOff
        EventType.PUMP_BLOCKED,
        EventType.UNKNOWN,
        -> true
    }

    companion object {
        /** All ordinary event types shown as individual switches in the UI. */
        val configurableTypes: List<EventType> = listOf(
            EventType.PUMP_STARTED,
            EventType.PUMP_STOPPED,
            EventType.LIGHT_ON,
            EventType.LIGHT_OFF,
            EventType.HEATER_ON,
            EventType.HEATER_OFF,
            EventType.COMPRESSOR_ON,
            EventType.COMPRESSOR_OFF,
        )
    }
}