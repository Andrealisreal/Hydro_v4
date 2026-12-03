package hydro.monitor.domain.model

import kotlin.test.Test
import kotlin.test.assertEquals
import kotlin.test.assertNull

class TelemetrySampleTest {
    @Test
    fun `from status keeps only reliable sensor fields`() {
        val status = HydroStatus(
            schemaVersion = 1,
            temperature = TemperatureInfo(status = "ok", c10 = 196),
            climate = ClimateInfo(status = "disconnected", temperatureC10 = 247, humidityCentiPercent = 5834),
            waterQuality = WaterQualityInfo(
                ph = PhInfo(status = "ok", milli = 7125),
                tds = TdsInfo(status = "ok", ppm = 1250),
            ),
        )

        val sample = TelemetrySample.fromStatus(status, 123_456L)

        assertEquals(196, sample?.liquidTemperatureC10)
        assertNull(sample?.airTemperatureC10)
        assertNull(sample?.humidityCentiPercent)
        assertEquals(7125, sample?.phMilli)
        assertEquals(1250, sample?.tdsPpm)
    }

    @Test
    fun `from status returns null without a reliable reading`() {
        val status = HydroStatus(
            schemaVersion = 1,
            temperature = TemperatureInfo(status = "disconnected", c10 = 196),
            climate = ClimateInfo(status = "no_data", temperatureC10 = 247, humidityCentiPercent = 5834),
        )

        assertNull(TelemetrySample.fromStatus(status, 123_456L))
    }
}