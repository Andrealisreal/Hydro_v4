package hydro.monitor.domain.text

import hydro.monitor.domain.model.EventType
import hydro.monitor.domain.model.HydroEvent
import java.time.Instant
import java.time.LocalDateTime
import java.time.ZoneId
import java.time.format.DateTimeFormatter
import java.util.Locale

/** Russian operator-facing names and details for the persistent event feed. */
object EventTextFormatter {
    fun title(event: HydroEvent): String = when (event.eventType) {
        EventType.PUMP_STARTED -> "Полив начался"
        EventType.PUMP_STOPPED -> "Полив завершён"
        EventType.PUMP_BLOCKED -> "Полив не выполнен"
        EventType.LIGHT_ON -> "Освещение включено"
        EventType.LIGHT_OFF -> "Освещение выключено"
        EventType.HEATER_ON -> "Нагреватель включён"
        EventType.HEATER_OFF -> "Нагреватель выключен"
        EventType.COMPRESSOR_ON -> "Компрессор включён"
        EventType.COMPRESSOR_OFF -> "Компрессор выключен"
        EventType.UNKNOWN -> "Неизвестное событие"
    }

    fun dateTime(event: HydroEvent): String {
        val formatter = DateTimeFormatter.ofPattern("dd.MM.yyyy HH:mm:ss", Locale("ru", "RU"))
        if (event.timeReliable == true && event.local != null) {
            return runCatching { LocalDateTime.parse(event.local).format(formatter) }
                .getOrElse { phoneDateTime(event, formatter) }
        }
        return phoneDateTime(event, formatter)
    }

    fun duration(event: HydroEvent): String? = event.durationMs?.let {
        "Время работы: ${MonitorTextFormatter.duration(it)}"
    }

    fun detail(event: HydroEvent): String? = when {
        event.eventType == EventType.PUMP_BLOCKED && event.reason != null ->
            BlockReasonLocalizer.localizeEvent(event)
        event.eventType == EventType.UNKNOWN -> event.type
        else -> null
    }

    private fun phoneDateTime(event: HydroEvent, formatter: DateTimeFormatter): String =
        event.receivedAtEpochMs
            ?.let { Instant.ofEpochMilli(it).atZone(ZoneId.systemDefault()).format(formatter) }
            ?: "Дата и время неизвестны"
}