package hydro.monitor.domain.model

import kotlin.test.Test
import kotlin.test.assertEquals

class StatusFreshnessTest {

    @Test
    fun `null age is UNKNOWN`() {
        assertEquals(Freshness.UNKNOWN, StatusFreshness.of(null))
    }

    @Test
    fun `fresh boundary is inclusive`() {
        assertEquals(Freshness.FRESH, StatusFreshness.of(0L))
        assertEquals(Freshness.FRESH, StatusFreshness.of(StatusFreshness.FRESH_AGE_MS))
    }

    @Test
    fun `aging sits between fresh and stale`() {
        assertEquals(Freshness.AGING, StatusFreshness.of(StatusFreshness.FRESH_AGE_MS + 1))
        assertEquals(Freshness.AGING, StatusFreshness.of(StatusFreshness.STALE_AGE_MS))
    }

    @Test
    fun `stale starts after stale threshold`() {
        assertEquals(Freshness.STALE, StatusFreshness.of(StatusFreshness.STALE_AGE_MS + 1))
        assertEquals(Freshness.STALE, StatusFreshness.of(60 * 60 * 1000L))
    }
}