package hydro.monitor.domain.state

import hydro.monitor.domain.model.Availability
import hydro.monitor.domain.mqtt.MqttInboundMessage
import hydro.monitor.domain.profile.ConnectionProfile
import kotlin.test.Test
import kotlin.test.assertEquals
import kotlin.test.assertIs
import kotlin.test.assertNull

class MqttMessageReducerTest {
    private val profile = ConnectionProfile(
        host = "broker.example",
        port = 8883,
        username = "hydro",
        rootTopic = "hydro",
        deviceId = "dev-01",
        clientId = "hydro-android-test0001",
    )
    private val reducer = MqttMessageReducer(maxEvents = 2)

    @Test
    fun `availability online updates state`() {
        val result = reducer.apply(profile, message("hydro/dev-01/availability", "online"))
        assertIs<ReductionResult.Applied>(result)
        assertEquals(Availability.ONLINE, result.state.availability)
    }

    @Test
    fun `unknown availability is ignored`() {
        val result = reducer.apply(profile, message("hydro/dev-01/availability", "maybe"))
        assertEquals(IgnoredMessageReason.UnknownAvailability, (result as ReductionResult.Ignored).reason)
    }

    @Test
    fun `offline resets deduplication session`() {
        reducer.apply(profile, event(1))
        reducer.apply(profile, message("hydro/dev-01/availability", "offline"))
        val replay = reducer.apply(profile, event(1))
        assertIs<ReductionResult.NewEvent>(replay)
        assertEquals(2, reducer.state().events.size)
    }

    @Test
    fun `valid status is stored with receive timestamp`() {
        val result = reducer.apply(profile, message("hydro/dev-01/status", """{"schema_version":1}""", 42L))
        assertIs<ReductionResult.Applied>(result)
        assertEquals(42L, result.state.statusReceivedAtMs)
        assertEquals(1, result.state.status?.schemaVersion)
    }

    @Test
    fun `invalid status is ignored without replacing previous snapshot`() {
        reducer.apply(profile, message("hydro/dev-01/status", """{"schema_version":1}""", 1L))
        val result = reducer.apply(profile, message("hydro/dev-01/status", "{}", 2L))
        assertIs<ReductionResult.Ignored>(result)
        assertEquals(1L, reducer.state().statusReceivedAtMs)
    }

    @Test
    fun `foreign topic is ignored`() {
        val result = reducer.apply(profile, message("hydro/other/status", "{}"))
        assertEquals(IgnoredMessageReason.ForeignTopic, (result as ReductionResult.Ignored).reason)
    }

    @Test
    fun `event with wrong device id is ignored`() {
        val result = reducer.apply(profile, message("hydro/dev-01/events/pump", eventJson(1, "other")))
        assertEquals(IgnoredMessageReason.WrongDeviceId, (result as ReductionResult.Ignored).reason)
    }

    @Test
    fun `duplicate event is ignored`() {
        assertIs<ReductionResult.NewEvent>(reducer.apply(profile, event(1)))
        assertEquals(IgnoredMessageReason.DuplicateEvent, (reducer.apply(profile, event(1)) as ReductionResult.Ignored).reason)
    }

    @Test
    fun `event history is bounded newest first`() {
        reducer.apply(profile, event(1))
        reducer.apply(profile, event(2))
        reducer.apply(profile, event(3))
        assertEquals(listOf(3L, 2L), reducer.state().events.map { it.eventId })
    }

    @Test
    fun `reset clears status and session events`() {
        reducer.apply(profile, message("hydro/dev-01/status", """{"schema_version":1}""", 1L))
        reducer.apply(profile, event(1))
        reducer.resetSession()
        assertNull(reducer.state().status)
        assertNull(reducer.state().statusReceivedAtMs)
        assertEquals(listOf(1L), reducer.state().events.map { it.eventId })
        assertEquals(Availability.UNKNOWN, reducer.state().availability)
    }

    @Test
    fun `zero event history limit is rejected`() {
        kotlin.test.assertFailsWith<IllegalArgumentException> { MqttMessageReducer(maxEvents = 0) }
    }

    private fun event(id: Long): MqttInboundMessage =
        message("hydro/dev-01/events/pump", eventJson(id, profile.deviceId), id * 100L)

    private fun eventJson(id: Long, deviceId: String): String =
        """{"schema_version":1,"event_id":$id,"device_id":"$deviceId","type":"pump_started"}"""

    private fun message(topic: String, payload: String, time: Long = 0L) =
        MqttInboundMessage(topic, payload, time)
}