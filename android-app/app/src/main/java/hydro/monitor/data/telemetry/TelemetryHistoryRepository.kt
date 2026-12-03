package hydro.monitor.data.telemetry

import androidx.datastore.core.DataStore
import androidx.datastore.preferences.core.Preferences
import androidx.datastore.preferences.core.edit
import androidx.datastore.preferences.core.stringPreferencesKey
import hydro.monitor.domain.model.TelemetrySample
import kotlinx.coroutines.flow.Flow
import kotlinx.coroutines.flow.map
import kotlinx.serialization.builtins.ListSerializer
import kotlinx.serialization.json.Json

/** Persistent local history of controller telemetry used only by Android charts. */
interface TelemetryHistoryRepository {
    val samples: Flow<List<TelemetrySample>>

    suspend fun append(sample: TelemetrySample, nowMs: Long = System.currentTimeMillis())
}

/**
 * Preferences DataStore implementation with one sample per minute and a 48-hour
 * retention window. Minute bucketing prevents a one-second MQTT heartbeat from
 * growing the preferences file to hundreds of thousands of entries.
 */
class DataStoreTelemetryHistoryRepository(
    private val dataStore: DataStore<Preferences>,
    private val clock: () -> Long = { System.currentTimeMillis() },
) : TelemetryHistoryRepository {
    override val samples: Flow<List<TelemetrySample>> = dataStore.data.map { preferences ->
        normalize(decode(preferences[KEY_SAMPLES]), clock())
    }

    override suspend fun append(sample: TelemetrySample, nowMs: Long) {
        if (!sample.hasValue()) return
        dataStore.edit { preferences ->
            val existing = decode(preferences[KEY_SAMPLES])
            val byBucket = LinkedHashMap<Long, TelemetrySample>()
            (existing + sample).forEach { candidate ->
                val bucket = candidate.bucketStartMs()
                val previous = byBucket[bucket]
                if (previous == null) {
                    byBucket[bucket] = candidate
                } else if (candidate.timestampMs >= previous.timestampMs) {
                    byBucket[bucket] = merge(previous, candidate)
                }
            }
            val bounded = normalize(byBucket.values.toList(), nowMs)
            preferences[KEY_SAMPLES] = json.encodeToString(ListSerializer(TelemetrySample.serializer()), bounded)
        }
    }

    private fun decode(encoded: String?): List<TelemetrySample> = encoded
        ?.let { runCatching { json.decodeFromString(ListSerializer(TelemetrySample.serializer()), it) }.getOrNull() }
        .orEmpty()

    private fun normalize(samples: List<TelemetrySample>, nowMs: Long): List<TelemetrySample> {
        val cutoff = nowMs - TelemetrySample.RETENTION_MS
        val byBucket = LinkedHashMap<Long, TelemetrySample>()
        samples
            .filter { it.hasValue() && it.timestampMs >= cutoff && it.timestampMs <= nowMs }
            .sortedBy { it.timestampMs }
            .forEach { sample ->
                val bucket = sample.bucketStartMs()
                byBucket[bucket] = byBucket[bucket]?.let { merge(it, sample) } ?: sample
            }
        return byBucket.values.sortedBy { it.timestampMs }.takeLast(MAX_SAMPLES)
    }

    private fun merge(previous: TelemetrySample, current: TelemetrySample): TelemetrySample =
        TelemetrySample(
            timestampMs = current.timestampMs,
            liquidTemperatureC10 = current.liquidTemperatureC10 ?: previous.liquidTemperatureC10,
            airTemperatureC10 = current.airTemperatureC10 ?: previous.airTemperatureC10,
            humidityCentiPercent = current.humidityCentiPercent ?: previous.humidityCentiPercent,
            phMilli = current.phMilli ?: previous.phMilli,
            tdsPpm = current.tdsPpm ?: previous.tdsPpm,
        )

    private companion object {
        const val MAX_SAMPLES = 48 * 60 + 1
        val KEY_SAMPLES = stringPreferencesKey("telemetry_history.json")
        val json = Json {
            ignoreUnknownKeys = true
            explicitNulls = false
        }
    }
}