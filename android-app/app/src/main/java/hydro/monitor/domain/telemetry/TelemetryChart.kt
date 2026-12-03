package hydro.monitor.domain.telemetry

import hydro.monitor.domain.model.TelemetrySample

/** Independent chart series available on the Android charts screen. */
enum class TelemetryMetric {
    LIQUID_TEMPERATURE,
    AIR_TEMPERATURE,
    HUMIDITY,
    PH,
    TDS_PPM,
}

/** A value ready for plotting after invalid/missing readings have been removed. */
data class TelemetryPoint(
    val timestampMs: Long,
    val value: Double,
)

data class TelemetryWindow(
    val startMs: Long,
    val endMs: Long,
)

data class ChartScale(
    val minimum: Double,
    val maximum: Double,
    val labels: List<Double>,
)

fun telemetryWindow(samples: List<TelemetrySample>, hours: Int): TelemetryWindow? {
    val endMs = samples.maxOfOrNull { it.timestampMs } ?: return null
    val boundedHours = hours.coerceIn(MIN_CHART_HOURS, MAX_CHART_HOURS)
    return TelemetryWindow(
        startMs = endMs - boundedHours * HOUR_MS,
        endMs = endMs,
    )
}

fun visibleTelemetrySamples(samples: List<TelemetrySample>, hours: Int): List<TelemetrySample> {
    val window = telemetryWindow(samples, hours) ?: return emptyList()
    return samples.filter { it.timestampMs in window.startMs..window.endMs }
}

fun TelemetrySample.valueFor(metric: TelemetryMetric): Double? = when (metric) {
    TelemetryMetric.LIQUID_TEMPERATURE -> liquidTemperatureC10?.div(10.0)
    TelemetryMetric.AIR_TEMPERATURE -> airTemperatureC10?.div(10.0)
    TelemetryMetric.HUMIDITY -> humidityCentiPercent?.div(100.0)
    TelemetryMetric.PH -> phMilli?.div(1000.0)
    TelemetryMetric.TDS_PPM -> tdsPpm?.toDouble()
}

fun List<TelemetrySample>.pointsFor(metric: TelemetryMetric): List<TelemetryPoint> =
    asSequence()
        .mapNotNull { sample -> sample.valueFor(metric)?.let { TelemetryPoint(sample.timestampMs, it) } }
        .toList()

fun chartScale(points: List<TelemetryPoint>, metric: TelemetryMetric): ChartScale? {
    if (points.isEmpty()) return null
    if (metric == TelemetryMetric.HUMIDITY) {
        return ChartScale(
            minimum = 0.0,
            maximum = 100.0,
            labels = listOf(0.0, 25.0, 50.0, 75.0, 100.0),
        )
    }
    if (metric == TelemetryMetric.PH) {
        return ChartScale(0.0, 14.0, listOf(0.0, 3.5, 7.0, 10.5, 14.0))
    }

    val dataMinimum = points.minOf { it.value }
    val dataMaximum = points.maxOf { it.value }
    val dataRange = (dataMaximum - dataMinimum).coerceAtLeast(1.0)
    val padding = (dataRange * 0.1).coerceAtLeast(0.5)
    val minimum = kotlin.math.floor(dataMinimum - padding)
    val maximum = kotlin.math.ceil(dataMaximum + padding)
    val step = (maximum - minimum) / 4.0
    return ChartScale(
        minimum = minimum,
        maximum = maximum,
        labels = (0..4).map { index -> minimum + step * index },
    )
}

const val MIN_CHART_HOURS = 1
const val MAX_CHART_HOURS = 48
private const val HOUR_MS = 60L * 60L * 1_000L