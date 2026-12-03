package hydro.monitor.domain.connection

/**
 * Reconnect delays for the Android MQTT client, mirroring the ESP32 pattern
 * 5 / 10 / 20 / 30 seconds. Attempts beyond the table stay at the last delay.
 */
class BackoffSchedule(
    private val delaysMs: LongArray = longArrayOf(5_000L, 10_000L, 20_000L, 30_000L),
) {
    /** @param attempt 1-based failed attempt counter. */
    fun delayForAttempt(attempt: Int): Long {
        require(attempt >= 1) { "attempt must be >= 1, got $attempt" }
        val index = (attempt - 1).coerceAtMost(delaysMs.size - 1)
        return delaysMs[index]
    }
}
