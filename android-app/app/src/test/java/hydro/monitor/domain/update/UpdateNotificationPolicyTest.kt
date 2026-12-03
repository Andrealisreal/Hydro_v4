package hydro.monitor.domain.update

import kotlin.test.Test
import kotlin.test.assertEquals
import hydro.monitor.domain.notifications.NotificationDestination

class UpdateNotificationPolicyTest {
    @Test
    fun `same product version and channel is notified once`() {
        val policy = UpdateNotificationPolicy()
        val catalog = UpdateCatalog(
            catalogVersion = 1,
            channel = "stable",
            app = AppUpdateInfo(versionName = "0.5.3", versionCode = 2),
        )

        val notifications = policy.onCatalog(catalog, installedAppVersionCode = 1, installedFirmwareVersion = null)
        assertEquals(1, notifications.size)
        assertEquals(NotificationDestination.UPDATES, notifications.single().destination)
        assertEquals(0, policy.onCatalog(catalog, installedAppVersionCode = 1, installedFirmwareVersion = null).size)
    }

    @Test
    fun `stable app and controller updates are independent`() {
        val policy = UpdateNotificationPolicy()
        val catalog = UpdateCatalog(
            catalogVersion = 1,
            channel = "stable",
            app = AppUpdateInfo(versionName = "0.5.3", versionCode = 2),
            controller = ControllerUpdateInfo(
                model = "Piranha ESP32 v2",
                firmwareVersion = "0.1.2",
                webVersion = "0.2.1",
            ),
        )

        assertEquals(2, policy.onCatalog(catalog, 1, "0.1.1").size)
    }

    @Test
    fun `manual beta catalog can create a notification`() {
        val policy = UpdateNotificationPolicy()
        val catalog = UpdateCatalog(
            catalogVersion = 1,
            channel = UpdateChannel.BETA.wireValue,
            app = AppUpdateInfo(versionName = "0.5.5", versionCode = 4),
        )

        assertEquals(1, policy.onCatalog(catalog, installedAppVersionCode = 1, installedFirmwareVersion = null).size)
    }
}