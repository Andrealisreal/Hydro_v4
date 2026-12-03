package hydro.monitor.domain.notifications

import kotlin.test.Test
import kotlin.test.assertFalse
import kotlin.test.assertTrue

class NotificationPermissionDecisionTest {
    @Test
    fun `granted notification permission allows service start`() {
        assertTrue(NotificationPermissionDecision.shouldStartService(notificationPermissionGranted = true))
    }

    @Test
    fun `denied notification permission prevents service start`() {
        assertFalse(NotificationPermissionDecision.shouldStartService(notificationPermissionGranted = false))
    }
}