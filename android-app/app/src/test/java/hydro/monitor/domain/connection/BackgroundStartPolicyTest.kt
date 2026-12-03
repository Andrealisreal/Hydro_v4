package hydro.monitor.domain.connection

import kotlin.test.Test
import kotlin.test.assertEquals
import kotlin.test.assertFalse
import kotlin.test.assertTrue

class BackgroundStartPolicyTest {
    @Test
    fun `complete saved configuration starts the monitor`() {
        assertTrue(BackgroundStartPolicy.shouldStart(true, true, true, true, true))
    }

    @Test
    fun `missing prerequisite prevents background start`() {
        val cases = listOf(
            booleanArrayOf(false, true, true, true, true),
            booleanArrayOf(true, false, true, true, true),
            booleanArrayOf(true, true, false, true, true),
            booleanArrayOf(true, true, true, false, true),
            booleanArrayOf(true, true, true, true, false),
        )

        cases.forEach { values ->
            assertFalse(
                BackgroundStartPolicy.shouldStart(
                    hasProfile = values[0],
                    passwordPresent = values[1],
                    backgroundMonitoringEnabled = values[2],
                    autoStartEnabled = values[3],
                    notificationPermissionGranted = values[4],
                ),
            )
        }
    }

    @Test
    fun `disabling background monitoring keeps foreground runtime`() {
        assertEquals(
            BackgroundMonitoringAction.KEEP_FOREGROUND_RUNTIME,
            BackgroundMonitoringPolicy.action(false),
        )
    }

    @Test
    fun `enabling background monitoring starts background service`() {
        assertEquals(
            BackgroundMonitoringAction.START_BACKGROUND_SERVICE,
            BackgroundMonitoringPolicy.action(true),
        )
    }
}