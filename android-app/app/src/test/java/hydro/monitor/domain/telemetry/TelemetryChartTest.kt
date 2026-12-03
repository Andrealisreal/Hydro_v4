package hydro.monitor.domain.telemetry

import hydro.monitor.domain.model.TelemetrySample
import kotlin.test.Test
import kotlin.test.assertEquals
import kotlin.test.assertTrue

class TelemetryChartTest {
    @Test
    fun `visible range clamps to one through forty eight hours`() {
        val samples = listOf(
            sample(0L, liquid = 180),
            sample(2L * HOUR_MS, liquid = 181),
            sample(49L * HOUR_MS, liquid = 182),
        )

        assertEquals(listOf(49L * HOUR_MS), visibleTelemetrySamples(samples, 0).map { it.timestampMs })
        assertEquals(listOf(2L * HOUR_MS, 49L * HOUR_MS), visibleTelemetrySamples(samples, 48).map { it.timestampMs })
        assertEquals(listOf(2L * HOUR_MS, 49L * HOUR_MS), visibleTelemetrySamples(samples, 100).map { it.timestampMs })
    }

    @Test
    fun `points use independent fields and omit missing readings`() {
        val samples = listOf(
            sample(1_000L, liquid = 196, air = null, humidity = 5834),
            sample(2_000L, liquid = null, air = 247, humidity = null),
        )

        assertEquals(listOf(19.6), samples.pointsFor(TelemetryMetric.LIQUID_TEMPERATURE).map { it.value })
        assertEquals(listOf(24.7), samples.pointsFor(TelemetryMetric.AIR_TEMPERATURE).map { it.value })
        assertEquals(listOf(58.34), samples.pointsFor(TelemetryMetric.HUMIDITY).map { it.value })
    }

    @Test
    fun `points expose ph and ppm values`() {
        val samples = listOf(sample(1_000L, ph = 7125, ppm = 1250))

        assertEquals(listOf(7.125), samples.pointsFor(TelemetryMetric.PH).map { it.value })
        assertEquals(listOf(1250.0), samples.pointsFor(TelemetryMetric.TDS_PPM).map { it.value })
    }

    @Test
    fun `ph chart uses fixed zero to fourteen scale`() {
        val scale = chartScale(listOf(TelemetryPoint(1_000L, 7.1)), TelemetryMetric.PH)

        assertEquals(0.0, scale?.minimum)
        assertEquals(14.0, scale?.maximum)
    }

    @Test
    fun `chart scale uses fixed humidity range`() {
        val scale = chartScale(
            listOf(TelemetryPoint(1_000L, 48.2), TelemetryPoint(2_000L, 52.7)),
            TelemetryMetric.HUMIDITY,
        )

        assertEquals(0.0, scale?.minimum)
        assertEquals(100.0, scale?.maximum)
        assertEquals(listOf(0.0, 25.0, 50.0, 75.0, 100.0), scale?.labels)
    }

    @Test
    fun `chart scale pads temperature data and keeps all values inside`() {
        val points = listOf(TelemetryPoint(1_000L, 19.6), TelemetryPoint(2_000L, 20.1))

        val scale = chartScale(points, TelemetryMetric.LIQUID_TEMPERATURE)

        assertTrue(scale != null)
        assertTrue(scale.minimum < 19.6)
        assertTrue(scale.maximum > 20.1)
        assertEquals(5, scale.labels.size)
    }

    @Test
    fun `telemetry window remains fixed when latest points are sparse`() {
        val samples = listOf(
            sample(10L * HOUR_MS, liquid = 190),
            sample(10L * HOUR_MS + 30L * 60L * 1_000L, liquid = 191),
        )

        val window = telemetryWindow(samples, 48)

        assertEquals(10L * HOUR_MS - 48L * HOUR_MS + 30L * 60L * 1_000L, window?.startMs)
        assertEquals(10L * HOUR_MS + 30L * 60L * 1_000L, window?.endMs)
    }

    private fun sample(
        timestamp: Long,
        liquid: Int? = null,
        air: Int? = null,
        humidity: Int? = null,
        ph: Int? = null,
        ppm: Int? = null,
    ) = TelemetrySample(timestamp, liquid, air, humidity, ph, ppm)

    private companion object {
        const val HOUR_MS = 60L * 60L * 1_000L
    }
}