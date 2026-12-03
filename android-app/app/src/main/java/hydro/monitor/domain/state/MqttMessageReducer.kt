package hydro.monitor.domain.state

import hydro.monitor.domain.model.Availability
import hydro.monitor.domain.model.HydroEvent
import hydro.monitor.domain.parser.EventJsonParser
import hydro.monitor.domain.parser.ParseFailure
import hydro.monitor.domain.parser.ParseResult
import hydro.monitor.domain.parser.StatusJsonParser
import hydro.monitor.domain.mqtt.MqttInboundMessage
import hydro.monitor.domain.notifications.EventDeduplicator
import hydro.monitor.domain.profile.ConnectionProfile
import hydro.monitor.domain.profile.TopicKind
import hydro.monitor.domain.profile.TopicLayout

/**
 * Reduces read-only MQTT messages into monitor state. The reducer owns no
 * Android or MQTT-library state and therefore can be tested with fixtures.
 */
class MqttMessageReducer(
    private val statusParser: StatusJsonParser = StatusJsonParser(),
    private val eventParser: EventJsonParser = EventJsonParser(),
    private val eventDeduplicator: EventDeduplicator = EventDeduplicator(),
    private val maxEvents: Int = MAX_EVENTS,
) {
    init {
        require(maxEvents > 0) { "maxEvents must be positive" }
    }

    private var state = HydroMonitorState()

    /** Current reduced state. */
    fun state(): HydroMonitorState = state

    /** Starts a fresh MQTT session without retaining stale status or events. */
    fun resetSession() {
        eventDeduplicator.resetSession()
        state = state.copy(
            availability = Availability.UNKNOWN,
            status = null,
            statusReceivedAtMs = null,
            message = null,
        )
    }

    /** Restores the durable event feed without marking restored events as new. */
    fun restoreEvents(events: List<HydroEvent>) {
        state = state.copy(events = events.take(maxEvents))
    }

    /** Applies one message belonging to [profile]; foreign topics are ignored. */
    fun apply(profile: ConnectionProfile, message: MqttInboundMessage): ReductionResult {
        return when (TopicLayout.classify(profile.rootTopic, profile.deviceId, message.topic)) {
            TopicKind.AVAILABILITY -> applyAvailability(message.payload)
            TopicKind.STATUS -> applyStatus(message.payload, message.receivedAtMs)
            TopicKind.EVENT -> applyEvent(profile, message)
            TopicKind.OTHER -> ReductionResult.Ignored(IgnoredMessageReason.ForeignTopic)
        }
    }

    private fun applyAvailability(payload: String): ReductionResult {
        val availability = Availability.fromWire(payload.trim())
        if (availability == Availability.UNKNOWN) {
            return ReductionResult.Ignored(IgnoredMessageReason.UnknownAvailability)
        }
        if (availability == Availability.OFFLINE) {
            eventDeduplicator.resetSession()
        }
        state = state.copy(availability = availability, message = null)
        return ReductionResult.Applied(state)
    }

    private fun applyStatus(payload: String, receivedAtMs: Long): ReductionResult {
        return when (val result = statusParser.parse(payload)) {
            is ParseResult.Success -> {
                state = state.copy(
                    status = result.value,
                    statusReceivedAtMs = receivedAtMs,
                    message = null,
                )
                ReductionResult.Applied(state)
            }
            is ParseResult.Failure -> ReductionResult.Ignored(IgnoredMessageReason.InvalidStatus(result.reason))
        }
    }

    private fun applyEvent(profile: ConnectionProfile, message: MqttInboundMessage): ReductionResult {
        return when (val result = eventParser.parse(message.payload)) {
            is ParseResult.Success -> {
                val event = result.value.copy(receivedAtEpochMs = message.receivedAtMs)
                if (event.deviceId != profile.deviceId) {
                    return ReductionResult.Ignored(IgnoredMessageReason.WrongDeviceId)
                }
                if (!eventDeduplicator.markSeen(event.deviceId, event.eventId, message.receivedAtMs, event.bootId)) {
                    return ReductionResult.Ignored(IgnoredMessageReason.DuplicateEvent)
                }
                state = state.copy(
                    events = (listOf(event) + state.events).take(maxEvents),
                    message = null,
                )
                ReductionResult.NewEvent(state, event)
            }
            is ParseResult.Failure -> ReductionResult.Ignored(IgnoredMessageReason.InvalidEvent(result.reason))
        }
    }

    private companion object {
        const val MAX_EVENTS = 100
    }
}

/** Result of applying one inbound MQTT message. */
sealed interface ReductionResult {
    data class Applied(val state: HydroMonitorState) : ReductionResult
    data class NewEvent(val state: HydroMonitorState, val event: HydroEvent) : ReductionResult
    data class Ignored(val reason: IgnoredMessageReason) : ReductionResult
}

/** Reasons that a message is deliberately not exposed to the UI. */
sealed interface IgnoredMessageReason {
    data object ForeignTopic : IgnoredMessageReason
    data object UnknownAvailability : IgnoredMessageReason
    data object WrongDeviceId : IgnoredMessageReason
    data object DuplicateEvent : IgnoredMessageReason
    data class InvalidStatus(val failure: ParseFailure) : IgnoredMessageReason
    data class InvalidEvent(val failure: ParseFailure) : IgnoredMessageReason
}