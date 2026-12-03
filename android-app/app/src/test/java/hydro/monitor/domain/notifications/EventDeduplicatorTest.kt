package hydro.monitor.domain.notifications

import kotlin.test.Test
import kotlin.test.assertEquals
import kotlin.test.assertFalse
import kotlin.test.assertTrue

class EventDeduplicatorTest {

    @Test
    fun `first event is not a duplicate and is marked`() {
        val dedup = EventDeduplicator()
        assertTrue(dedup.markSeen("hydro-01", 42L, nowMs = 1_000L))
        assertTrue(dedup.isDuplicate("hydro-01", 42L, nowMs = 2_000L))
    }

    @Test
    fun `same pair on a different device is not a duplicate`() {
        val dedup = EventDeduplicator()
        dedup.markSeen("hydro-01", 42L, nowMs = 1_000L)
        assertFalse(dedup.isDuplicate("hydro-02", 42L, nowMs = 2_000L))
    }

    @Test
    fun `same event id in a different boot is not a duplicate`() {
        val dedup = EventDeduplicator()
        dedup.markSeen("hydro-01", 42L, nowMs = 1_000L, bootId = 10L)
        assertFalse(dedup.isDuplicate("hydro-01", 42L, nowMs = 2_000L, bootId = 11L))
    }

    @Test
    fun `expired keys are evicted`() {
        val dedup = EventDeduplicator(keyTtlMs = 1_000L)
        dedup.markSeen("hydro-01", 42L, nowMs = 1_000L)
        assertTrue(dedup.isDuplicate("hydro-01", 42L, nowMs = 1_999L))
        assertFalse(dedup.isDuplicate("hydro-01", 42L, nowMs = 2_001L))
    }

    @Test
    fun `resetSession clears all keys`() {
        val dedup = EventDeduplicator()
        dedup.markSeen("hydro-01", 42L, nowMs = 1_000L)
        dedup.resetSession()
        assertFalse(dedup.isDuplicate("hydro-01", 42L, nowMs = 2_000L))
    }

    @Test
    fun `size is bounded by maxKeys`() {
        val dedup = EventDeduplicator(maxKeys = 3, keyTtlMs = Long.MAX_VALUE)
        dedup.markSeen("hydro-01", 1L, nowMs = 1_000L)
        dedup.markSeen("hydro-01", 2L, nowMs = 1_000L)
        dedup.markSeen("hydro-01", 3L, nowMs = 1_000L)
        dedup.markSeen("hydro-01", 4L, nowMs = 1_000L)
        assertEquals(3, dedup.size())
        // The eldest key (event 1) was evicted, so it can be marked again.
        assertFalse(dedup.isDuplicate("hydro-01", 1L, nowMs = 2_000L))
    }
}