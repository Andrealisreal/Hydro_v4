package hydro.monitor.domain.update

import kotlin.test.Test
import kotlin.test.assertFalse
import kotlin.test.assertTrue

class UpdateScreenPolicyTest {
    @Test
    fun `opening updates screen refreshes stable channel`() {
        assertTrue(shouldAutoCheckWhenUpdatesScreenOpens(UpdateChannel.STABLE))
    }

    @Test
    fun `opening updates screen does not refresh beta channel`() {
        assertFalse(shouldAutoCheckWhenUpdatesScreenOpens(UpdateChannel.BETA))
    }
}