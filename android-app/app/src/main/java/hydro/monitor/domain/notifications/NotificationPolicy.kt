package hydro.monitor.domain.notifications

import hydro.monitor.domain.model.EventType
import hydro.monitor.domain.model.HydroEvent
import hydro.monitor.domain.text.BlockReasonLocalizer

/** Notification channels, matching android-app/docs/NOTIFICATIONS.md. */
enum class NotificationChannel(val id: String) {
    CONNECTION("hydro_connection"),
    WATERING("hydro_watering"),
    SAFETY("hydro_safety"),
    DIAGNOSTICS("hydro_diagnostics"),
    UPDATES("hydro_updates"),
}

enum class NotificationDestination {
    MONITOR,
    UPDATES,
}

/** Ready-to-post notification content. */
data class NotificationSpec(
    val channel: NotificationChannel,
    val title: String,
    val text: String,
    val destination: NotificationDestination = NotificationDestination.MONITOR,
)

/**
 * Inputs the policy needs beyond the event itself.
 *
 * @param isFirstMessageAfterConnect suppress recovered/retained noise right
 *   after a reconnect (docs/NOTIFICATIONS.md section 4).
 * @param eventNotificationSettings master and per-event switches for ordinary
 *   load transitions; safety events do not use these switches.
 */
data class NotificationContext(
    val isFirstMessageAfterConnect: Boolean = false,
    val eventNotificationSettings: EventNotificationSettings = EventNotificationSettings(),
    val installationName: String? = null,
)

/**
 * Decides whether an event produces a system notification and what it says.
 * Pure logic without Android dependencies; the notifications layer posts the
 * returned [NotificationSpec].
 */
class NotificationPolicy(private val reasonLocalizer: BlockReasonLocalizer = BlockReasonLocalizer) {

    fun decide(event: HydroEvent, context: NotificationContext): NotificationSpec? {
        if (context.isFirstMessageAfterConnect) return null
        if (!context.eventNotificationSettings.isEnabled(event.eventType) && event.eventType != EventType.PUMP_BLOCKED) return null
        val install = context.installationName
        return when (event.eventType) {
            EventType.PUMP_STARTED -> spec(
                NotificationChannel.WATERING,
                "Полив начался",
                install?.let { "$it: насос включён" } ?: "Насос включён",
            )
            EventType.PUMP_STOPPED ->
                spec(
                    NotificationChannel.WATERING,
                    "Полив завершён",
                    install?.let { "$it: насос выключен" } ?: "Насос выключен",
                )
            EventType.PUMP_BLOCKED -> spec(
                NotificationChannel.SAFETY,
                "Полив не выполнен",
                reasonLocalizer.localizeEvent(event),
            )
            EventType.LIGHT_ON -> spec(NotificationChannel.DIAGNOSTICS, "Освещение включено", "Освещение включено")
            EventType.LIGHT_OFF -> spec(NotificationChannel.DIAGNOSTICS, "Освещение выключено", "Освещение выключено")
            EventType.HEATER_ON -> spec(NotificationChannel.DIAGNOSTICS, "Нагреватель включён", "Нагреватель включён")
            EventType.HEATER_OFF -> spec(NotificationChannel.DIAGNOSTICS, "Нагреватель выключен", "Нагреватель выключен")
            EventType.COMPRESSOR_ON -> spec(NotificationChannel.DIAGNOSTICS, "Компрессор включён", "Компрессор включён")
            EventType.COMPRESSOR_OFF -> spec(NotificationChannel.DIAGNOSTICS, "Компрессор выключен", "Компрессор выключен")
            EventType.UNKNOWN -> null
        }
    }

    /**
     * Decides a notification for a status-derived alarm transition
     * (low level latch / critical I2C). These arrive via status snapshots,
     * not via the event feed (MQTT_PROTOCOL.md section 5).
     */
    fun decideAlarm(
        alarm: AlarmType,
        active: Boolean,
        context: NotificationContext,
    ): NotificationSpec? {
        if (context.isFirstMessageAfterConnect) return null
        val install = context.installationName
        return when {
            alarm == AlarmType.LOW_LEVEL_LATCHED && active -> spec(
                NotificationChannel.SAFETY,
                "Авария: низкий уровень жидкости",
                "Насос и нагреватель заблокированы до перезапуска контроллера",
            )
            alarm == AlarmType.CRITICAL_I2C && active -> spec(
                NotificationChannel.SAFETY,
                "Авария: потерян модуль I2C",
                "Пропал модуль 0x09 или 0x10 — нагрузки в безопасном состоянии",
            )
            alarm == AlarmType.CRITICAL_I2C && !active -> spec(
                NotificationChannel.DIAGNOSTICS,
                "Модуль I2C восстановлен",
                install?.let { "$it: связь с модулями 0x09/0x10 снова в норме" }
                    ?: "Связь с модулями 0x09/0x10 снова в норме",
            )
            else -> null
        }
    }

    /** Offline availability transition, handled outside the event feed. */
    fun decideOffline(wasOnline: Boolean): NotificationSpec? =
        if (wasOnline) {
            spec(
                NotificationChannel.CONNECTION,
                "Связь с установкой потеряна",
                "ESP32 перестал отвечать по MQTT",
            )
        } else {
            null
        }

    private fun spec(channel: NotificationChannel, title: String, text: String): NotificationSpec =
        NotificationSpec(channel, title, text)
}

