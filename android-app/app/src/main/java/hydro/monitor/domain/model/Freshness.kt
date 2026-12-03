package hydro.monitor.domain.model

/**
 * How fresh the last retained status is. "Connected" alone never implies
 * freshness: the UI always shows the age of the last status separately.
 */
enum class Freshness {
    UNKNOWN,
    FRESH,
    AGING,
    STALE,
}

object StatusFreshness {
    /** A status younger than this is considered fresh. ESP32 heartbeat is 1 s. */
    const val FRESH_AGE_MS = 10_000L

    /** A status older than this is considered stale. */
    const val STALE_AGE_MS = 60_000L

    /** @param ageMs age of the last status in milliseconds, null when never received. */
    fun of(ageMs: Long?): Freshness = when {
        ageMs == null -> Freshness.UNKNOWN
        ageMs <= FRESH_AGE_MS -> Freshness.FRESH
        ageMs <= STALE_AGE_MS -> Freshness.AGING
        else -> Freshness.STALE
    }
}
