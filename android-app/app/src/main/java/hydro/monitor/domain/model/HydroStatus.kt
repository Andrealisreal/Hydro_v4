package hydro.monitor.domain.model

import kotlinx.serialization.SerialName
import kotlinx.serialization.Serializable

/**
 * Status fields used by the Android monitor from the snapshot published by ESP32
 * to `<root_topic>/<device_id>/status`. The wire payload is the same JSON as HTTP
 * `GET /api/status` plus a mandatory top-level `schema_version` (see docs/API.md
 * and android-app/docs/MQTT_PROTOCOL.md).
 *
 * Only [schemaVersion] is mandatory. Every block is optional so that a partial
 * or forward-compatible payload never crashes the app. The climate thresholds
 * from `settings` are modelled because they are used to explain the current
 * climate state; unrelated diagnostic fields remain ignored by the parser.
 */
@Serializable
data class HydroStatus(
    @SerialName("schema_version") val schemaVersion: Int,
    @SerialName("firmware") val firmware: String? = null,
    @SerialName("firmware_version") val firmwareVersion: String? = null,
    @SerialName("web_version") val webVersion: String? = null,
    @SerialName("uptime_ms") val uptimeMs: Long? = null,
    @SerialName("reset_reason") val resetReason: Int? = null,
    @SerialName("heap") val heap: HeapInfo? = null,
    @SerialName("time") val time: TimeInfo? = null,
    @SerialName("temperature") val temperature: TemperatureInfo? = null,
    @SerialName("climate") val climate: ClimateInfo? = null,
    @SerialName("water_quality") val waterQuality: WaterQualityInfo? = null,
    @SerialName("i2c") val i2c: I2cInfo? = null,
    @SerialName("loads") val loads: LoadsInfo? = null,
    @SerialName("automation") val automation: AutomationInfo? = null,
    @SerialName("safety") val safety: SafetyInfo? = null,
    @SerialName("service") val service: ServiceInfo? = null,
    @SerialName("floats") val floats: FloatsInfo? = null,
    @SerialName("net") val net: NetInfo? = null,
    @SerialName("log") val log: LogInfo? = null,
    @SerialName("web") val web: WebInfo? = null,
    @SerialName("led") val led: LedInfo? = null,
    @SerialName("mqtt") val mqtt: MqttInfo? = null,
    @SerialName("settings") val settings: SettingsInfo? = null,
)

@Serializable
data class HeapInfo(
    @SerialName("free") val free: Int? = null,
    @SerialName("min_free") val minFree: Int? = null,
)

@Serializable
data class TimeInfo(
    @SerialName("reliable") val reliable: Boolean? = null,
    @SerialName("status") val status: String? = null,
    @SerialName("local") val local: String? = null,
    @SerialName("utc_offset_minutes") val utcOffsetMinutes: Int? = null,
    @SerialName("suspect") val suspect: Boolean? = null,
    @SerialName("network_fallback") val networkFallback: Boolean? = null,
    @SerialName("grace_remaining_ms") val graceRemainingMs: Long? = null,
    @SerialName("rtc") val rtc: String? = null,
    @SerialName("rtc_valid") val rtcValid: Boolean? = null,
    @SerialName("net") val net: String? = null,
    @SerialName("delta_s") val deltaS: Int? = null,
    @SerialName("current_delta_s") val currentDeltaS: Int? = null,
    @SerialName("syncs") val syncs: Int? = null,
    @SerialName("rtc_fail") val rtcFail: Int? = null,
)

@Serializable
data class TemperatureInfo(
    @SerialName("status") val status: String? = null,
    @SerialName("c10") val c10: Int? = null,
    @SerialName("updates") val updates: Long? = null,
    @SerialName("suspect") val suspect: Boolean? = null,
    @SerialName("grace_remaining_ms") val graceRemainingMs: Long? = null,
    @SerialName("bus") val bus: String? = null,
    @SerialName("devices") val devices: Int? = null,
    @SerialName("line_state") val lineState: String? = null,
    @SerialName("pin") val pin: Int? = null,
    @SerialName("reset_tries") val resetTries: Int? = null,
    @SerialName("reset_hits") val resetHits: Int? = null,
    @SerialName("search_fails") val searchFails: Int? = null,
    @SerialName("recovery_attempts") val recoveryAttempts: Int? = null,
    @SerialName("recovery_successes") val recoverySuccesses: Int? = null,
    @SerialName("line_wiring") val lineWiring: String? = null,
    @SerialName("direct_reads") val directReads: Int? = null,
    @SerialName("direct_hits") val directHits: Int? = null,
    @SerialName("scratchpad") val scratchpad: String? = null,
    @SerialName("parasite") val parasite: Boolean? = null,
) {
    /**
     * Liquid temperature in Celsius, or null while the reading is not reliable
     * (temperature.status != "ok"). `c10` is tenths of a degree on the wire.
     */
    val celsius: Double?
        get() = if (status == "ok" && c10 != null) c10 / 10.0 else null
}

@Serializable
data class ClimateInfo(
    @SerialName("status") val status: String? = null,
    @SerialName("present") val present: Boolean? = null,
    @SerialName("address") val address: Int? = null,
    @SerialName("sda") val sda: Int? = null,
    @SerialName("scl") val scl: Int? = null,
    @SerialName("temperature_c10") val temperatureC10: Int? = null,
    @SerialName("humidity_centi_percent") val humidityCentiPercent: Int? = null,
    @SerialName("suspect") val suspect: Boolean? = null,
    @SerialName("grace_remaining_ms") val graceRemainingMs: Long? = null,
    @SerialName("reads") val reads: Long? = null,
    @SerialName("updates") val updates: Long? = null,
    @SerialName("failures") val failures: Long? = null,
) {
    val temperatureCelsius: Double?
        get() = if (status == "ok" && temperatureC10 != null) temperatureC10 / 10.0 else null

    val humidityPercent: Double?
        get() = if (status == "ok" && humidityCentiPercent != null) humidityCentiPercent / 100.0 else null
}

@Serializable
data class WaterQualityInfo(
    @SerialName("ppm_scale") val ppmScale: Int? = null,
    @SerialName("reads") val reads: Long? = null,
    @SerialName("updates") val updates: Long? = null,
    @SerialName("failures") val failures: Long? = null,
    @SerialName("last_update_ms") val lastUpdateMs: Long? = null,
    @SerialName("ph") val ph: PhInfo? = null,
    @SerialName("tds") val tds: TdsInfo? = null,
)

@Serializable
data class PhInfo(
    @SerialName("status") val status: String? = null,
    @SerialName("present") val present: Boolean? = null,
    @SerialName("milli") val milli: Int? = null,
    @SerialName("stable") val stable: Boolean? = null,
    @SerialName("version") val version: Int? = null,
    @SerialName("known_milli_1") val knownMilli1: Int? = null,
    @SerialName("known_milli_2") val knownMilli2: Int? = null,
    @SerialName("ky_milli") val kyMilli: Int? = null,
    @SerialName("vstp_centi_mv") val vstpCentiMv: Int? = null,
    @SerialName("phn_milli") val phnMilli: Int? = null,
    @SerialName("vin_mv") val vinMv: Int? = null,
    @SerialName("vout_mv") val voutMv: Int? = null,
    @SerialName("vn_mv") val vnMv: Int? = null,
    @SerialName("calibration") val calibration: CalibrationInfo? = null,
) {
    val value: Double?
        get() = if (status == "ok" && milli != null) milli / 1000.0 else null
}

@Serializable
data class TdsInfo(
    @SerialName("status") val status: String? = null,
    @SerialName("present") val present: Boolean? = null,
    @SerialName("ppm") val ppm: Int? = null,
    @SerialName("module_ppm") val modulePpm: Int? = null,
    @SerialName("ec_milli_mscm") val ecMilliMscm: Long? = null,
    @SerialName("s_milli_mscm") val sMilliMscm: Long? = null,
    @SerialName("ro_ohm") val roOhm: Long? = null,
    @SerialName("vout_mv") val voutMv: Int? = null,
    @SerialName("temperature_c10") val temperatureC10: Int? = null,
    @SerialName("version") val version: Int? = null,
    @SerialName("known_ppm_1") val knownPpm1: Int? = null,
    @SerialName("known_ppm_2") val knownPpm2: Int? = null,
    @SerialName("frequency_hz") val frequencyHz: Int? = null,
    @SerialName("kp_centi") val kpCenti: Int? = null,
    @SerialName("calibration") val calibration: CalibrationInfo? = null,
)

@Serializable
data class CalibrationInfo(
    @SerialName("active") val active: Boolean? = null,
    @SerialName("stage") val stage: Int? = null,
    @SerialName("info") val info: Int? = null,
    @SerialName("result_known") val resultKnown: Boolean? = null,
    @SerialName("result_ok") val resultOk: Boolean? = null,
)

@Serializable
data class SettingsInfo(
    @SerialName("air_temperature_min_c10") val airTemperatureMinC10: Int? = null,
    @SerialName("air_temperature_max_c10") val airTemperatureMaxC10: Int? = null,
    @SerialName("humidity_min_centi_percent") val humidityMinCentiPercent: Int? = null,
    @SerialName("humidity_max_centi_percent") val humidityMaxCentiPercent: Int? = null,
) {
    val airTemperatureMinCelsius: Double?
        get() = airTemperatureMinC10?.div(10.0)

    val airTemperatureMaxCelsius: Double?
        get() = airTemperatureMaxC10?.div(10.0)

    val humidityMinPercent: Double?
        get() = humidityMinCentiPercent?.div(100.0)

    val humidityMaxPercent: Double?
        get() = humidityMaxCentiPercent?.div(100.0)
}

@Serializable
data class I2cInfo(
    @SerialName("mask") val mask: Int? = null,
    @SerialName("critical") val critical: Boolean? = null,
    @SerialName("polls") val polls: Long? = null,
    @SerialName("devices") val devices: I2cDevicesInfo? = null,
)

@Serializable
data class I2cDevicesInfo(
    @SerialName("light") val light: Boolean? = null,
    @SerialName("heater_pump") val heaterPump: Boolean? = null,
    @SerialName("fan_pump") val fanPump: Boolean? = null,
    @SerialName("rtc") val rtc: Boolean? = null,
    @SerialName("ph") val ph: Boolean? = null,
    @SerialName("tds") val tds: Boolean? = null,
)

@Serializable
data class LoadsInfo(
    @SerialName("light") val light: Boolean? = null,
    @SerialName("heater") val heater: Boolean? = null,
    @SerialName("fans") val fans: Boolean? = null,
    @SerialName("pump_pwm") val pumpPwm: Int? = null,
    @SerialName("compressor") val compressor: Boolean? = null,
)

@Serializable
data class AutomationInfo(
    @SerialName("stage") val stage: Int? = null,
    @SerialName("day") val day: Int? = null,
    @SerialName("calendar_used") val calendarUsed: Boolean? = null,
    @SerialName("window_open") val windowOpen: Boolean? = null,
    @SerialName("night") val night: Boolean? = null,
    @SerialName("pump_phase") val pumpPhase: String? = null,
    @SerialName("pump_held") val pumpHeld: Boolean? = null,
    @SerialName("pump_starts_total") val pumpStartsTotal: Long? = null,
    @SerialName("pump_starts_window") val pumpStartsWindow: Long? = null,
    @SerialName("pump_starts_today") val pumpStartsToday: Long? = null,
    @SerialName("pump_remaining_ms") val pumpRemainingMs: Long? = null,
    @SerialName("pump_elapsed_ms") val pumpElapsedMs: Long? = null,
    @SerialName("pump_phase_total_ms") val pumpPhaseTotalMs: Long? = null,
    @SerialName("pump_run_seconds") val pumpRunSeconds: Long? = null,
    @SerialName("pump_pause_minutes") val pumpPauseMinutes: Long? = null,
    @SerialName("pump_last_pause_ms") val pumpLastPauseMs: Long? = null,
    @SerialName("pump_last_run_ms") val pumpLastRunMs: Long? = null,
    @SerialName("heater_on_elapsed_ms") val heaterOnElapsedMs: Long? = null,
    @SerialName("heater_on_total_ms") val heaterOnTotalMs: Long? = null,
    @SerialName("heater_on_count") val heaterOnCount: Long? = null,
    @SerialName("heater_pause_remaining_ms") val heaterPauseRemainingMs: Long? = null,
    @SerialName("heater_min_pause_s") val heaterMinPauseS: Long? = null,
    @SerialName("fan_phase_remaining_ms") val fanPhaseRemainingMs: Long? = null,
    @SerialName("fan_phase_elapsed_ms") val fanPhaseElapsedMs: Long? = null,
    @SerialName("fan_phase_total_ms") val fanPhaseTotalMs: Long? = null,
    @SerialName("fan_on_seconds") val fanOnSeconds: Long? = null,
    @SerialName("fan_off_seconds") val fanOffSeconds: Long? = null,
    @SerialName("fan_mode") val fanMode: String? = null,
    @SerialName("hold_remaining_ms") val holdRemainingMs: Long? = null,
)

@Serializable
data class SafetyInfo(
    @SerialName("low_level_latched") val lowLevelLatched: Boolean? = null,
    @SerialName("overflow") val overflow: Boolean? = null,
    @SerialName("pump_allowed") val pumpAllowed: Boolean? = null,
    @SerialName("heater_allowed") val heaterAllowed: Boolean? = null,
    @SerialName("watering_allowed") val wateringAllowed: Boolean? = null,
    @SerialName("loads_safe_required") val loadsSafeRequired: Boolean? = null,
)

/**
 * Service-mode snapshot (docs/API.md `service` block). The `channels`
 * substructure is not part of the typed contract yet: its field names are not
 * fixed in docs/API.md, so the app ignores it until the schema is documented.
 */
@Serializable
data class ServiceInfo(
    @SerialName("active") val active: Boolean? = null,
    @SerialName("remaining_ms") val remainingMs: Long? = null,
    @SerialName("pending_commands") val pendingCommands: Int? = null,
    @SerialName("commands_total") val commandsTotal: Long? = null,
    @SerialName("refused_total") val refusedTotal: Long? = null,
    @SerialName("manual_watering_allowed") val manualWateringAllowed: Boolean? = null,
    @SerialName("manual_watering_reason") val manualWateringReason: String? = null,
)

/** Float-switch wiring and triggering (docs/API.md `floats` block). */
@Serializable
data class FloatsInfo(
    @SerialName("min_raw_high") val minRawHigh: Boolean? = null,
    @SerialName("max_raw_high") val maxRawHigh: Boolean? = null,
    @SerialName("min_triggered") val minTriggered: Boolean? = null,
    @SerialName("max_triggered") val maxTriggered: Boolean? = null,
    @SerialName("min_active_high") val minActiveHigh: Boolean? = null,
    @SerialName("max_active_high") val maxActiveHigh: Boolean? = null,
    @SerialName("min_wiring") val minWiring: String? = null,
    @SerialName("max_wiring") val maxWiring: String? = null,
)

@Serializable
data class LedInfo(
    @SerialName("on") val on: Boolean? = null,
)

@Serializable
data class NetInfo(
    @SerialName("connected") val connected: Boolean? = null,
    @SerialName("state") val state: String? = null,
    @SerialName("ip") val ip: String? = null,
    @SerialName("ssid") val ssid: String? = null,
    @SerialName("rssi") val rssi: Int? = null,
    @SerialName("attempt") val attempt: Int? = null,
    @SerialName("connects") val connects: Long? = null,
    @SerialName("disconnects") val disconnects: Long? = null,
    @SerialName("last_outage_ms") val lastOutageMs: Long? = null,
    @SerialName("longest_outage_ms") val longestOutageMs: Long? = null,
)

@Serializable
data class LogInfo(
    @SerialName("accepted") val accepted: Long? = null,
    @SerialName("dropped") val dropped: Long? = null,
    @SerialName("suppressed") val suppressed: Long? = null,
)

@Serializable
data class WebInfo(
    @SerialName("requests") val requests: Long? = null,
    @SerialName("truncated") val truncated: Long? = null,
    @SerialName("last_client") val lastClient: String? = null,
)

@Serializable
data class MqttInfo(
    @SerialName("state") val state: String? = null,
    @SerialName("enabled") val enabled: Boolean? = null,
    @SerialName("has_password") val hasPassword: Boolean? = null,
    @SerialName("port") val port: Int? = null,
    @SerialName("reconnects") val reconnects: Long? = null,
    @SerialName("publish_failures") val publishFailures: Long? = null,
    @SerialName("last_publish_ms") val lastPublishMs: Long? = null,
    @SerialName("host") val host: String? = null,
    @SerialName("username") val username: String? = null,
    @SerialName("device_id") val deviceId: String? = null,
    @SerialName("root_topic") val rootTopic: String? = null,
)

