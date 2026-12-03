package hydro.monitor.domain.profile

/**
 * Deterministic topic layout of the first release (docs/MQTT_PROTOCOL.md §2-5).
 * The app only subscribes and never publishes.
 */
object TopicLayout {

    fun availabilityTopic(rootTopic: String, deviceId: String): String = "$rootTopic/$deviceId/availability"

    fun statusTopic(rootTopic: String, deviceId: String): String = "$rootTopic/$deviceId/status"

    fun eventsFilter(rootTopic: String, deviceId: String): String = "$rootTopic/$deviceId/events/#"

    fun subscribeFilters(rootTopic: String, deviceId: String): List<String> =
        listOf(
            availabilityTopic(rootTopic, deviceId),
            statusTopic(rootTopic, deviceId),
            eventsFilter(rootTopic, deviceId),
        )

    /** Routes an inbound topic to its kind; unknown/foreign topics map to [TopicKind.OTHER]. */
    fun classify(rootTopic: String, deviceId: String, topic: String): TopicKind = when (topic) {
        availabilityTopic(rootTopic, deviceId) -> TopicKind.AVAILABILITY
        statusTopic(rootTopic, deviceId) -> TopicKind.STATUS
        else -> if (topic.startsWith("$rootTopic/$deviceId/events/")) TopicKind.EVENT else TopicKind.OTHER
    }
}

enum class TopicKind { AVAILABILITY, STATUS, EVENT, OTHER }
