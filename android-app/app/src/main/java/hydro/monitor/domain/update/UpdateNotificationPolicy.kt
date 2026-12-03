package hydro.monitor.domain.update

import hydro.monitor.domain.notifications.NotificationChannel
import hydro.monitor.domain.notifications.NotificationDestination
import hydro.monitor.domain.notifications.NotificationSpec

/**
 * Produces at most one notification for a product/version/channel tuple.
 * Notification delivery never starts an installation.
 */
class UpdateNotificationPolicy {
    private val notifiedKeys = mutableSetOf<String>()

    fun onCatalog(
        catalog: UpdateCatalog,
        installedAppVersionCode: Int,
        installedFirmwareVersion: String?,
    ): List<NotificationSpec> {
        val result = mutableListOf<NotificationSpec>()
        val channel = catalog.channel
        val app = catalog.app
        if (app != null && UpdateEvaluator.app(installedAppVersionCode, app) == UpdateAvailability.AVAILABLE) {
            val key = "app:${app.versionCode}:$channel"
            if (notifiedKeys.add(key)) {
                result += NotificationSpec(
                    NotificationChannel.UPDATES,
                    "Доступно обновление Hydro Monitor",
                    "Приложение: ${app.versionName}",
                    NotificationDestination.UPDATES,
                )
            }
        }
        val controller = catalog.controller
        if (controller != null &&
            UpdateEvaluator.controller(installedFirmwareVersion, controller) == UpdateAvailability.AVAILABLE
        ) {
            val key = "controller:${controller.firmwareVersion}:$channel"
            if (notifiedKeys.add(key)) {
                result += NotificationSpec(
                    NotificationChannel.UPDATES,
                    "Доступно обновление контроллера Hydro",
                    "МК: ${controller.firmwareVersion} · веб: ${controller.webVersion}",
                    NotificationDestination.UPDATES,
                )
            }
        }
        return result
    }

    fun reset() {
        notifiedKeys.clear()
    }
}