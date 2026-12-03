package hydro.monitor.domain.text

import hydro.monitor.domain.model.AutomationInfo
import hydro.monitor.domain.model.ClimateInfo
import hydro.monitor.domain.model.TemperatureInfo
import hydro.monitor.domain.model.TimeInfo
import hydro.monitor.domain.model.SettingsInfo
import kotlin.test.Test
import kotlin.test.assertEquals

class MonitorTextFormatterTest {
    @Test
    fun `duration matches web monitor units`() {
        assertEquals("0 с", MonitorTextFormatter.duration(0L))
        assertEquals("59 с", MonitorTextFormatter.duration(59_999L))
        assertEquals("2 мин 3 с", MonitorTextFormatter.duration(123_000L))
        assertEquals("1 ч 2 мин", MonitorTextFormatter.duration(3_723_000L))
    }

    @Test
    fun `duration handles missing and negative values`() {
        assertEquals("нет данных", MonitorTextFormatter.duration(null))
        assertEquals("0 с", MonitorTextFormatter.duration(-1L))
    }

    @Test
    fun `temperature renders sensor failures and valid value`() {
        assertEquals("19.6 °C", MonitorTextFormatter.temperature(TemperatureInfo("ok", 196)))
        assertEquals("датчик не отвечает", MonitorTextFormatter.temperature(TemperatureInfo("disconnected")))
        assertEquals("значение вне диапазона", MonitorTextFormatter.temperature(TemperatureInfo("out_of_range")))
        assertEquals("нет данных", MonitorTextFormatter.temperature(null))
    }

    @Test
    fun `climate renders temperature humidity and stale warning`() {
        val climate = ClimateInfo(status = "ok", present = true, temperatureC10 = 247, humidityCentiPercent = 5834)
        assertEquals("24.7 °C", MonitorTextFormatter.climateTemperature(climate))
        assertEquals("58.34 %", MonitorTextFormatter.climateHumidity(climate))
        assertEquals("нет", MonitorTextFormatter.climateWarning(climate))
        assertEquals("датчик не найден", MonitorTextFormatter.climateWarning(ClimateInfo(status = "disconnected", present = false)))
    }

    @Test
    fun `climate state compares values with configured limits`() {
        val settings = SettingsInfo(180, 280, 4000, 7000)
        assertEquals("холодно", MonitorTextFormatter.climateTemperatureState(ClimateInfo("ok", temperatureC10 = 179, humidityCentiPercent = 5000), settings))
        assertEquals("нормально", MonitorTextFormatter.climateTemperatureState(ClimateInfo("ok", temperatureC10 = 200, humidityCentiPercent = 5000), settings))
        assertEquals("жарко", MonitorTextFormatter.climateTemperatureState(ClimateInfo("ok", temperatureC10 = 281, humidityCentiPercent = 5000), settings))
        assertEquals("сухо", MonitorTextFormatter.climateHumidityState(ClimateInfo("ok", temperatureC10 = 200, humidityCentiPercent = 3999), settings))
        assertEquals("влажно", MonitorTextFormatter.climateHumidityState(ClimateInfo("ok", temperatureC10 = 200, humidityCentiPercent = 7001), settings))
    }

    @Test
    fun `time status preserves web warning priority`() {
        assertEquals("недостоверно", MonitorTextFormatter.timeStatus(TimeInfo(reliable = false, suspect = true)))
        assertEquals("работает по NTP-резерву", MonitorTextFormatter.timeStatus(TimeInfo(reliable = true, networkFallback = true)))
        assertEquals("часы молчат, карантин", MonitorTextFormatter.timeStatus(TimeInfo(reliable = true, suspect = true)))
        assertEquals("достоверно", MonitorTextFormatter.timeStatus(TimeInfo(reliable = true)))
    }

    @Test
    fun `stage and cycle match web labels`() {
        val automation = AutomationInfo(
            stage = 2,
            day = 4,
            calendarUsed = true,
            windowOpen = true,
            pumpPhase = "running",
            pumpRunSeconds = 30,
            pumpPauseMinutes = 5,
        )
        assertEquals("2 · день 4", MonitorTextFormatter.stage(automation))
        assertEquals("календарный", MonitorTextFormatter.stageMode(automation))
        assertEquals("открыто", MonitorTextFormatter.window(automation))
        assertEquals("работает", MonitorTextFormatter.pumpPhase(automation.pumpPhase))
        assertEquals("30 с / пауза 5 мин", MonitorTextFormatter.cycle(automation))
    }

    @Test
    fun `pump starts header uses current day count instead of lifetime total`() {
        val automation = AutomationInfo(pumpStartsTotal = 125, pumpStartsToday = 4)

        assertEquals("4", MonitorTextFormatter.pumpStartsToday(automation))
    }

    @Test
    fun `pump starts header shows placeholder when current day count is missing`() {
        assertEquals("—", MonitorTextFormatter.pumpStartsToday(null))
        assertEquals("—", MonitorTextFormatter.pumpStartsToday(AutomationInfo(pumpStartsTotal = 125)))
    }

    @Test
    fun `load and pwm expose unknown hardware instead of guessing`() {
        assertEquals("неизвестно", MonitorTextFormatter.load(false, true))
        assertEquals("включено", MonitorTextFormatter.load(true, true))
        assertEquals("выключен", MonitorTextFormatter.pwm(0))
        assertEquals("4095 из 4095 (100 %)", MonitorTextFormatter.pwm(4095))
        assertEquals("нет данных", MonitorTextFormatter.pwm(null))
    }

    @Test
    fun `i2c device renders availability explicitly`() {
        assertEquals("доступен", MonitorTextFormatter.i2cDevice(true))
        assertEquals("не найден", MonitorTextFormatter.i2cDevice(false))
        assertEquals("нет данных", MonitorTextFormatter.i2cDevice(null))
    }
}