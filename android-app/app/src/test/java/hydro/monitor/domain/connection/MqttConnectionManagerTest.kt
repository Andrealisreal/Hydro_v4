package hydro.monitor.domain.connection

import hydro.monitor.domain.model.ConnectionState
import hydro.monitor.domain.mqtt.ConnectFailure
import hydro.monitor.domain.mqtt.ConnectOutcome
import hydro.monitor.domain.mqtt.MqttInboundMessage
import hydro.monitor.domain.mqtt.TransportConfig
import hydro.monitor.mqtt.MqttTransport
import kotlinx.coroutines.flow.Flow
import kotlinx.coroutines.flow.MutableSharedFlow
import kotlinx.coroutines.flow.StateFlow
import kotlinx.coroutines.flow.first
import kotlinx.coroutines.runBlocking
import kotlinx.coroutines.yield
import kotlin.test.Test
import kotlin.test.assertEquals
import kotlin.test.assertNull
import kotlin.test.assertTrue

class MqttConnectionManagerTest {

    private val filters = listOf("hydro/dev-01/availability", "hydro/dev-01/status", "hydro/dev-01/events/#")
    private val config = TransportConfig(
        host = "m6.wqtt.ru",
        port = 21189,
        username = "hydro",
        password = "pw",
        clientId = "hydro-android-t3st0001",
    )

    private class FakeTransport : MqttTransport {
        val connectResults = ArrayDeque<ConnectOutcome>()
        var failAlways = false
        var subscribeFailsRemaining = 0
        var connectCalls = 0
        var subscribeCalls = 0
        var disconnectCalls = 0
        var lastSubscribeFilters: List<String>? = null

        private val _connectionLost = MutableSharedFlow<Unit>(extraBufferCapacity = 1)
        override val connectionLost: Flow<Unit> = _connectionLost

        override val messages: Flow<MqttInboundMessage> = MutableSharedFlow()

        override suspend fun connect(config: TransportConfig): ConnectOutcome {
            connectCalls++
            return when {
                failAlways -> ConnectOutcome.Failure(ConnectFailure.TRANSPORT, "boom")
                connectResults.isNotEmpty() -> connectResults.removeFirst()
                else -> ConnectOutcome.Success
            }
        }

        override suspend fun subscribe(filters: List<String>): Boolean {
            subscribeCalls++
            lastSubscribeFilters = filters
            if (subscribeFailsRemaining > 0) {
                subscribeFailsRemaining--
                return false
            }
            return true
        }

        override suspend fun disconnect() {
            disconnectCalls++
        }

        fun dropConnection() {
            _connectionLost.tryEmit(Unit)
        }
    }

    private val SHORT_SCHEDULE = BackoffSchedule(longArrayOf(5L, 5L, 5L, 5L))

    private fun manager(
        fake: FakeTransport,
        delays: MutableList<Long>? = null,
        schedule: BackoffSchedule = BackoffSchedule(),
    ): MqttConnectionManager {
        val injectedDelay: suspend (Long) -> Unit = if (delays == null) {
            { kotlinx.coroutines.delay(it) }
        } else {
            { ms -> delays.add(ms) }
        }
        return MqttConnectionManager(fake, ConnectionStateMachine(schedule), injectedDelay)
    }

    private suspend fun awaitCondition(timeoutMs: Long = 5_000, condition: () -> Boolean) {
        val deadline = System.currentTimeMillis() + timeoutMs
        while (!condition()) {
            check(System.currentTimeMillis() < deadline) { "condition not met within ${timeoutMs}ms" }
            yield()
        }
    }


    @Test
    fun `connects subscribes and reaches CONNECTED`() = runBlocking {
        val fake = FakeTransport()
        val manager = manager(fake)
        manager.start(config, filters, this)

        manager.state.first { it == ConnectionState.CONNECTED }
        assertEquals(1, fake.connectCalls)
        assertEquals(1, fake.subscribeCalls)
        assertEquals(filters, fake.lastSubscribeFilters)
        assertNull(manager.lastFailure)

        manager.stop()
        assertEquals(ConnectionState.DISCONNECTED, manager.state.value)
        awaitCondition { fake.disconnectCalls >= 1 }
    }

    @Test
    fun `failed connect backs off with contract delay and retries`() = runBlocking {
        val fake = FakeTransport().apply {
            connectResults.add(ConnectOutcome.Failure(ConnectFailure.TRANSPORT, "boom"))
        }
        val delays = mutableListOf<Long>()
        val manager = manager(fake, delays)
        manager.start(config, filters, this)

        manager.state.first { it == ConnectionState.CONNECTED }
        assertEquals(2, fake.connectCalls)
        assertEquals(listOf(5_000L), delays)
        assertNull(manager.lastFailure) // cleared after the successful retry

        manager.stop()
    }

    @Test
    fun `connection loss triggers backoff and automatic reconnect`() = runBlocking {
        val fake = FakeTransport()
        val manager = manager(fake, schedule = SHORT_SCHEDULE)
        manager.start(config, filters, this)
        manager.state.first { it == ConnectionState.CONNECTED }

        fake.dropConnection()
        awaitCondition { fake.connectCalls == 2 }
        assertEquals(ConnectionState.CONNECTED, manager.state.value)
        assertEquals(2, fake.subscribeCalls) // re-subscribed after reconnect

        manager.stop()
    }

    @Test
    fun `subscribe rejection disconnects and reconnects`() = runBlocking {
        val fake = FakeTransport().apply { subscribeFailsRemaining = 1 }
        val manager = manager(fake, schedule = SHORT_SCHEDULE)
        manager.start(config, filters, this)

        awaitCondition { fake.subscribeCalls == 2 }
        assertEquals(2, fake.connectCalls)
        assertEquals(ConnectionState.CONNECTED, manager.state.value)
        assertTrue(fake.disconnectCalls >= 1)

        manager.stop()
    }

    @Test
    fun `persistent failure stays in BACKOFF and reports last failure`() = runBlocking {
        val fake = FakeTransport().apply { failAlways = true }
        val manager = manager(fake)
        manager.start(config, filters, this)

        manager.state.first { it == ConnectionState.BACKOFF }
        assertEquals(ConnectFailure.TRANSPORT, manager.lastFailure)

        manager.stop()
        assertEquals(ConnectionState.DISCONNECTED, manager.state.value)
        assertNull(manager.lastFailure)
    }

    @Test
    fun `restart replaces the previous session`() = runBlocking {
        val fake = FakeTransport()
        val manager = manager(fake)
        manager.start(config, filters, this)
        manager.state.first { it == ConnectionState.CONNECTED }

        manager.start(config, filters, this)
        awaitCondition { fake.connectCalls == 2 }
        assertEquals(ConnectionState.CONNECTED, manager.state.value)

        manager.stop()
    }
}
