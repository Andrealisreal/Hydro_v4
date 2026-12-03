package hydro.monitor.domain.model

import kotlinx.serialization.SerialName
import kotlinx.serialization.Serializable

/** One local, minute-bucketed telemetry sample received from the controller. */
@Serializable
data class TelemetrySample(
    @SerialName("timestamp_ms") val timestampMs: Long,
    @SerialName("liquid_temperature_c10") val liquidTemperatureC10: Int? = null,
    @SerialName("air_temperature_c10") val airTemperatureC10: Int? = null,
    @SerialName("humidity_centi_percent") val humidityCentiPercent: Int? = null,
    @SerialName("ph_milli") val phMilli: Int? = null,
    @SerialName("tds_ppm") val tdsPpm: Int? = null,
) {
    fun bucketStartMs(): Long = timestampMs / SAMPLE_INTERVAL_MS * SAMPLE_INTERVAL_MS

    fun hasValue(): Boolean = liquidTemperatureC10 != null ||
        airTemperatureC10 != null || humidityCentiPercent != null ||
        phMilli != null || tdsPpm != null

    companion object {
        const val RETENTION_MS = 48L * 60L * 60L * 1_000L
        const val SAMPLE_INTERVAL_MS = 60L * 1_000L

        /** Converts the status contract into a chart sample without inventing failed readings. */
        fun fromStatus(status: HydroStatus, timestampMs: Long): TelemetrySample? {
            val liquid = status.temperature
                ?.takeIf { it.status == "ok" }
                ?.c10
            val climate = status.climate?.takeIf { it.status == "ok" }
            val sample = TelemetrySample(
                timestampMs = timestampMs,
                liquidTemperatureC10 = liquid,
                airTemperatureC10 = climate?.temperatureC10,
                humidityCentiPercent = climate?.humidityCentiPercent,
                phMilli = status.waterQuality?.ph?.takeIf { it.status == "ok" }?.milli,
                tdsPpm = status.waterQuality?.tds?.takeIf { it.status == "ok" }?.ppm,
            )
            return sample.takeIf(TelemetrySample::hasValue)
        }
    }
}