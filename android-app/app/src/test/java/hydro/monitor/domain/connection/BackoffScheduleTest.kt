package hydro.monitor.domain.connection

import kotlin.test.Test
import kotlin.test.assertEquals
import kotlin.test.assertFailsWith

class BackoffScheduleTest {

    @Test
    fun `default schedule follows 5 10 20 30`() {
        val schedule = BackoffSchedule()
        assertEquals(5_000L, schedule.delayForAttempt(1))
        assertEquals(10_000L, schedule.delayForAttempt(2))
        assertEquals(20_000L, schedule.delayForAttempt(3))
        assertEquals(30_000L, schedule.delayForAttempt(4))
    }

    @Test
    fun `attempts beyond the table stay at the last delay`() {
        val schedule = BackoffSchedule()
        assertEquals(30_000L, schedule.delayForAttempt(5))
        assertEquals(30_000L, schedule.delayForAttempt(100))
    }

    @Test
    fun `custom schedule is honored`() {
        val schedule = BackoffSchedule(longArrayOf(1_000L, 2_000L))
        assertEquals(1_000L, schedule.delayForAttempt(1))
        assertEquals(2_000L, schedule.delayForAttempt(2))
        assertEquals(2_000L, schedule.delayForAttempt(3))
    }

    @Test
    fun `attempt zero is rejected`() {
        assertFailsWith<IllegalArgumentException> { BackoffSchedule().delayForAttempt(0) }
    }
}