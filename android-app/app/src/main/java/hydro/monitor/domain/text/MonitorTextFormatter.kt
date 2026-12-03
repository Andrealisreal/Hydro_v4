package hydro.monitor.domain.text

import hydro.monitor.domain.model.AutomationInfo
import hydro.monitor.domain.model.ClimateInfo
import hydro.monitor.domain.model.TemperatureInfo
import hydro.monitor.domain.model.TimeInfo
import hydro.monitor.domain.model.SettingsInfo
import kotlin.math.roundToInt

/** Operator-facing Russian values shared by the Android dashboard sections. */
object MonitorTextFormatter {
    fun duration(milliseconds: Long?): String {
        if (milliseconds == null) return "нет данных"
        val totalSeconds = (milliseconds.coerceAtLeast(0L) / 1_000L)
        val hours = totalSeconds / 3_600L
        val minutes = (totalSeconds / 60L) % 60L
        val seconds = totalSeconds % 60L
        return when {
            hours > 0L -> "$hours ч $minutes мин"
            minutes > 0L -> "$minutes мин $seconds с"
            else -> "$seconds с"
        }
    }

    fun temperature(temperature: TemperatureInfo?): String = when (temperature?.status) {
        "ok" -> temperature.celsius?.let { "%.1f °C".format(java.util.Locale.ROOT, it) } ?: "нет данных"
        "disconnected" -> "датчик не отвечает"
        "out_of_range" -> "значение вне диапазона"
        "no_data" -> "нет данных"
        null -> "нет данных"
        else -> "неизвестно"
    }

    fun temperatureWarning(temperature: TemperatureInfo?): String = when {
        temperature == null -> "нет данных"
        temperature.suspect == true -> duration(temperature.graceRemainingMs)
        else -> "нет"
    }

    fun climateTemperature(climate: ClimateInfo?): String = when (climate?.status) {
        "ok" -> climate.temperatureCelsius?.let { "%.1f °C".format(java.util.Locale.ROOT, it) } ?: "нет данных"
        "disconnected" -> "датчик не отвечает"
        "out_of_range" -> "значение вне диапазона"
        "no_data", null -> "нет данных"
        else -> "неизвестно"
    }

    fun climateHumidity(climate: ClimateInfo?): String = when (climate?.status) {
        "ok" -> climate.humidityPercent?.let { "%.2f %%".format(java.util.Locale.ROOT, it) } ?: "нет данных"
        "disconnected" -> "датчик не отвечает"
        "out_of_range" -> "значение вне диапазона"
        "no_data", null -> "нет данных"
        else -> "неизвестно"
    }

    fun climateWarning(climate: ClimateInfo?): String = when {
        climate == null -> "нет данных"
        climate.suspect == true -> duration(climate.graceRemainingMs)
        climate.present == false -> "датчик не найден"
        else -> "нет"
    }

    fun climateTemperatureState(climate: ClimateInfo?, settings: SettingsInfo?): String {
        val value = climate?.temperatureCelsius ?: return "нет данных"
        val minimum = settings?.airTemperatureMinCelsius ?: return "нет данных"
        val maximum = settings.airTemperatureMaxCelsius ?: return "нет данных"
        return when {
            value < minimum -> "холодно"
            value > maximum -> "жарко"
            else -> "нормально"
        }
    }

    fun climateHumidityState(climate: ClimateInfo?, settings: SettingsInfo?): String {
        val value = climate?.humidityPercent ?: return "нет данных"
        val minimum = settings?.humidityMinPercent ?: return "нет данных"
        val maximum = settings.humidityMaxPercent ?: return "нет данных"
        return when {
            value < minimum -> "сухо"
            value > maximum -> "влажно"
            else -> "нормально"
        }
    }

    fun time(time: TimeInfo?): String =
        if (time?.reliable == true) time.local?.replace('T', ' ') ?: "нет данных" else "—"

    fun timeStatus(time: TimeInfo?): String = when {
        time == null -> "нет данных"
        time.reliable != true -> "недостоверно"
        time.networkFallback == true -> "работает по NTP-резерву"
        time.suspect == true -> "часы молчат, карантин"
        else -> "достоверно"
    }

    fun stage(automation: AutomationInfo?): String {
        val stage = automation?.stage ?: return "нет данных"
        val day = automation.day?.takeIf { it > 0 }?.toString() ?: "—"
        return "$stage · день $day"
    }

    fun stageMode(automation: AutomationInfo?): String = when (automation?.calendarUsed) {
        true -> "календарный"
        false -> "ручной"
        null -> "нет данных"
    }

    fun window(automation: AutomationInfo?): String = when (automation?.windowOpen) {
        true -> "открыто"
        false -> "закрыто"
        null -> "нет данных"
    }

    fun pumpPhase(phase: String?): String = when (phase) {
        "running" -> "работает"
        "paused" -> "пауза"
        "idle" -> "не идёт"
        null -> "нет данных"
        else -> phase
    }

    fun hold(automation: AutomationInfo?): String = when {
        automation == null -> "нет данных"
        automation.pumpHeld == true -> "полив заморожен"
        else -> "нет"
    }

    fun cycle(automation: AutomationInfo?): String = if (automation == null) {
        "нет данных"
    } else {
        "${automation.pumpRunSeconds ?: 0L} с / пауза ${automation.pumpPauseMinutes ?: 0L} мин"
    }

    fun pumpStartsToday(automation: AutomationInfo?): String =
        automation?.pumpStartsToday?.toString() ?: "—"

    fun pwm(value: Int?): String = when {
        value == null -> "нет данных"
        value <= 0 -> "выключен"
        else -> {
            val clamped = value.coerceIn(0, MAX_PWM)
            val percent = (clamped * 100.0 / MAX_PWM).roundToInt()
            "$clamped из $MAX_PWM ($percent %)"
        }
    }

    fun load(known: Boolean?, enabled: Boolean?): String = when {
        known != true || enabled == null -> "неизвестно"
        enabled -> "включено"
        else -> "выключено"
    }

    fun i2cDevice(present: Boolean?): String = when (present) {
        true -> "доступен"
        false -> "не найден"
        null -> "нет данных"
    }

    fun yesNo(value: Boolean?): String = when (value) {
        true -> "да"
        false -> "нет"
        null -> "нет данных"
    }

    fun onOff(value: Boolean?): String = when (value) {
        true -> "включено"
        false -> "выключено"
        null -> "нет данных"
    }

    fun triggered(value: Boolean?): String = when (value) {
        true -> "сработал"
        false -> "норма"
        null -> "нет данных"
    }

    private const val MAX_PWM = 4_095
}