package hydro.monitor.domain.model

import kotlinx.serialization.SerialName
import kotlinx.serialization.Serializable

/**
 * One automation event published to `<root_topic>/<device_id>/events/<category>`.
 * `event_id` is a numeric counter of the current ESP32 session; [bootId]
 * distinguishes controller restarts. [receivedAtEpochMs] is added locally by
 * Android when the controller time is unreliable and is not an MQTT field.
 */
@Serializable
data class HydroEvent(
    @SerialName("schema_version") val schemaVersion: Int,
    @SerialName("event_id") val eventId: Long,
    @SerialName("boot_id") val bootId: Long? = null,
    @SerialName("device_id") val deviceId: String,
    @SerialName("type") val type: String,
    @SerialName("uptime_ms") val uptimeMs: Long? = null,
    @SerialName("local") val local: String? = null,
    @SerialName("local_seconds") val localSeconds: Long? = null,
    @SerialName("time_reliable") val timeReliable: Boolean? = null,
    @SerialName("duration_ms") val durationMs: Long? = null,
    @SerialName("received_at_epoch_ms") val receivedAtEpochMs: Long? = null,
    @SerialName("reason") val reason: String? = null,
) {
    val eventType: EventType
        get() = EventType.fromWire(type)

    val blockReason: BlockReason?
        get() = reason?.let { BlockReason.fromWire(it) }
}

/**
 * Stable event type codes published by ESP32. Unknown wire values map to
 * [UNKNOWN]; the raw code stays available on [HydroEvent.type] for diagnostics.
 */
enum class EventType(val wire: String) {
    PUMP_STARTED("pump_started"),
    PUMP_STOPPED("pump_stopped"),
    PUMP_BLOCKED("pump_blocked"),
    LIGHT_ON("light_on"),
    LIGHT_OFF("light_off"),
    HEATER_ON("heater_on"),
    HEATER_OFF("heater_off"),
    COMPRESSOR_ON("compressor_on"),
    COMPRESSOR_OFF("compressor_off"),
    UNKNOWN("");

    companion object {
        fun fromWire(value: String): EventType =
            entries.firstOrNull { it.wire == value } ?: UNKNOWN
    }
}

/**
 * Stable `reason` codes of `pump_blocked` events. Unknown codes map to
 * [UNKNOWN] and are rendered by the localizer with the raw code kept.
 */
enum class BlockReason(val wire: String) {
    LOW_LEVEL_LATCHED("low_level_latched"),
    CRITICAL_I2C("critical_i2c"),
    TIME_UNRELIABLE("time_unreliable"),
    WINDOW_CLOSED("window_closed"),
    HOLD_ACTIVE("hold_active"),
    PWM_ZERO("pwm_zero"),
    STAGE_DURATION_ZERO("stage_duration_zero"),
    RELAY_APPLY_FAILED("relay_apply_failed"),
    UNKNOWN("");

    companion object {
        fun fromWire(value: String): BlockReason =
            entries.firstOrNull { it.wire == value } ?: UNKNOWN
    }
}

/** ESP32 availability published as retained Last Will / birth message. */
enum class Availability(val wire: String) {
    ONLINE("online"),
    OFFLINE("offline"),
    UNKNOWN("");

    companion object {
        fun fromWire(value: String): Availability =
            entries.firstOrNull { it.wire == value } ?: UNKNOWN
    }
}
