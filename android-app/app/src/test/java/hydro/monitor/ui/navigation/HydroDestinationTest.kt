package hydro.monitor.ui.navigation

import kotlin.test.Test
import kotlin.test.assertEquals
import kotlin.test.assertFalse

class HydroDestinationTest {
    @Test
    fun `bottom navigation is dashboard charts events settings`() {
        val routes = HydroDestination.entries
            .filter { it.showInBottomBar }
            .map { it.route }

        assertEquals(listOf("dashboard", "charts", "events", "settings"), routes)
        assertFalse(HydroDestination.ABOUT.showInBottomBar)
    }
}