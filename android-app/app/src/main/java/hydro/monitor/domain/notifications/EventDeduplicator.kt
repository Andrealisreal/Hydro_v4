package hydro.monitor.domain.notifications

/**
 * Remembers processed event keys so that redelivered MQTT messages never
 * produce duplicate notifications. The key is `device_id + event_id`
 * (docs/MQTT_PROTOCOL.md section 5); QoS 0 means redelivery is not expected,
 * but the guard is cheap and protects against duplicates in future QoS.
 *
 * The set is bounded and time-limited. Call [resetSession] when availability
 * goes offline: the ESP32 restarts its event counter per session.
 */
class EventDeduplicator(
    private val maxKeys: Int = 256,
    private val keyTtlMs: Long = 3_600_000L,
) {
    private val seen: LinkedHashMap<String, Long> =
        object : LinkedHashMap<String, Long>(0, 0.75f, false) {
            override fun removeEldestEntry(
                eldest: MutableMap.MutableEntry<String, Long>,
            ): Boolean = size > maxKeys
        }

    /** True when this (device, event) pair has already been processed. */
    fun isDuplicate(deviceId: String, eventId: Long, nowMs: Long, bootId: Long? = null): Boolean {
        evictExpired(nowMs)
        return seen.containsKey(key(deviceId, bootId, eventId))
    }

    /** Marks the pair as processed; returns true when it was new. */
    fun markSeen(deviceId: String, eventId: Long, nowMs: Long, bootId: Long? = null): Boolean {
        evictExpired(nowMs)
        val k = key(deviceId, bootId, eventId)
        if (seen.containsKey(k)) return false
        seen[k] = nowMs
        return true
    }

    /** Clears all keys, e.g. when the device session changed (offline -> online). */
    fun resetSession() {
        seen.clear()
    }

    fun size(): Int = seen.size

    private fun evictExpired(nowMs: Long) {
        val iterator = seen.entries.iterator()
        while (iterator.hasNext()) {
            val entry = iterator.next()
            if (nowMs - entry.value > keyTtlMs) iterator.remove()
        }
    }

    private fun key(deviceId: String, bootId: Long?, eventId: Long): String = "$deviceId#${bootId ?: "legacy"}#$eventId"
}
