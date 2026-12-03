package hydro.monitor.domain.state

import hydro.monitor.domain.model.Availability
import hydro.monitor.domain.model.ConnectionState
import hydro.monitor.domain.model.HydroEvent
import hydro.monitor.domain.model.HydroStatus
import hydro.monitor.domain.model.TelemetrySample
import hydro.monitor.domain.mqtt.ConnectFailure
import hydro.monitor.domain.profile.ConnectionProfile
import hydro.monitor.domain.profile.ProfileError
import hydro.monitor.domain.notifications.EventNotificationSettings
import hydro.monitor.domain.update.UpdateState
import hydro.monitor.domain.update.ControllerUpdateFailure

/** Immutable state rendered by the monitor screens. */
data class HydroMonitorState(
    val profile: ConnectionProfile? = null,
    val passwordPresent: Boolean = false,
    val backgroundMonitoringEnabled: Boolean = true,
    val autoStartEnabled: Boolean = true,
    val eventNotificationSettings: EventNotificationSettings = EventNotificationSettings(),
    val connectionState: ConnectionState = ConnectionState.DISCONNECTED,
    val connectionFailure: ConnectFailure? = null,
    val availability: Availability = Availability.UNKNOWN,
    val status: HydroStatus? = null,
    val statusReceivedAtMs: Long? = null,
    val telemetry: List<TelemetrySample> = emptyList(),
    val events: List<HydroEvent> = emptyList(),
    val updates: UpdateState = UpdateState(),
    val validationErrors: Set<ProfileError> = emptySet(),
    val message: MonitorMessage? = null,
)

/** Non-secret messages produced by profile actions. */
enum class MonitorMessage {
    PROFILE_SAVED,
    PASSWORD_UNAVAILABLE,
    CREDENTIAL_STORAGE_ERROR,
}