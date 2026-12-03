package hydro.monitor.domain.notifications

import hydro.monitor.domain.model.Availability
import hydro.monitor.domain.model.HydroEvent
import hydro.monitor.domain.model.HydroStatus

/**
 * Converts reduced MQTT session transitions into notification specifications.
 * The first valid message after a connection is deliberately silent so a
 * retained snapshot cannot look like a new watering event.
 */
class NotificationSessionGate(
    private val policy: NotificationPolicy = NotificationPolicy(),
    private val installationName: String? = null,
    private var eventNotificationSettings: EventNotificationSettings = EventNotificationSettings(),
) {
    private var alarmTracker = AlarmTracker()
    private var firstMessageAfterConnect = true
    private var deviceWasOnline = false
    private var hasStatusBaseline = false

    /** Resets first-message suppression and alarm history for a new connection. */
    fun reset() {
        firstMessageAfterConnect = true
        deviceWasOnline = false
        alarmTracker = AlarmTracker()
        hasStatusBaseline = false
    }

    /** Applies an availability transition, including an online-to-offline alarm. */
    fun onAvailability(availability: Availability): List<NotificationSpec> {
        val context = context()
        val result = if (availability == Availability.OFFLINE && deviceWasOnline) {
            listOfNotNull(policy.decideOffline(wasOnline = true))
        } else {
            emptyList()
        }
        deviceWasOnline = availability == Availability.ONLINE
        firstMessageAfterConnect = false
        return if (context.isFirstMessageAfterConnect) emptyList() else result
    }

    /** Applies status-derived low-level and critical-I²C alarm transitions. */
    fun onStatus(status: HydroStatus): List<NotificationSpec> {
        if (!hasStatusBaseline) {
            alarmTracker = AlarmTracker(status)
            hasStatusBaseline = true
            firstMessageAfterConnect = false
            return emptyList()
        }
        val context = context()
        val result = alarmTracker.update(status).mapNotNull { transition ->
            policy.decideAlarm(transition.alarm, transition.active, context)
        }
        firstMessageAfterConnect = false
        return result
    }

    /** Applies a new deduplicated MQTT event. */
    fun onEvent(event: HydroEvent): List<NotificationSpec> {
        val result = policy.decide(event, context())
        firstMessageAfterConnect = false
        return listOfNotNull(result)
    }

    /** Updates ordinary event preferences without affecting safety alarms. */
    fun setEventNotificationSettings(settings: EventNotificationSettings) {
        eventNotificationSettings = settings
    }

    private fun context(): NotificationContext = NotificationContext(
        isFirstMessageAfterConnect = firstMessageAfterConnect,
        eventNotificationSettings = eventNotificationSettings,
        installationName = installationName,
    )
}