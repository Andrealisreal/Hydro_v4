package hydro.monitor.domain.connection

import hydro.monitor.domain.model.ConnectionState
import hydro.monitor.domain.mqtt.ConnectFailure
import hydro.monitor.domain.mqtt.ConnectOutcome
import hydro.monitor.domain.mqtt.TransportConfig
import hydro.monitor.mqtt.MqttTransport
import kotlin.coroutines.coroutineContext
import kotlinx.coroutines.CoroutineScope
import kotlinx.coroutines.Job
import kotlinx.coroutines.cancelAndJoin
import kotlinx.coroutines.delay
import kotlinx.coroutines.flow.MutableStateFlow
import kotlinx.coroutines.flow.StateFlow
import kotlinx.coroutines.flow.asStateFlow
import kotlinx.coroutines.flow.firstOrNull
import kotlinx.coroutines.isActive
import kotlinx.coroutines.launch

/**
 * Orchestrates connect attempts, subscriptions and reconnect backoff over an
 * [MqttTransport], driving the pure [ConnectionStateMachine]. The backoff
 * schedule mirrors the ESP32 (5/10/20/30 s). Unit-testable with a fake
 * transport and an injected no-op delay; no broker required.
 *
 * ```
 * DISCONNECTED --start--> CONNECTING --success--> CONNECTED
 *                              |                         |
 *                              +--failure---> BACKOFF ---+--connectionLost--> BACKOFF
 *                                                    (retry after delay)
 * ```
 */
class MqttConnectionManager(
    private val transport: MqttTransport,
    private val stateMachine: ConnectionStateMachine = ConnectionStateMachine(),
    private val delay: suspend (Long) -> Unit = { kotlinx.coroutines.delay(it) },
) {
    private val _state = MutableStateFlow(ConnectionState.DISCONNECTED)
    val state: StateFlow<ConnectionState> = _state.asStateFlow()

    /** Inbound messages delivered by the active transport subscription. */
    val messages = transport.messages

    private val _lastFailureState = MutableStateFlow<ConnectFailure?>(null)
    val lastFailureState: StateFlow<ConnectFailure?> = _lastFailureState.asStateFlow()

    /** Reason of the last failed connect; null after a successful connect or manual disconnect. */
    var lastFailure: ConnectFailure? = null
        private set

    private var job: Job? = null
    private var scope: CoroutineScope? = null
    private var disconnectJob: Job? = null

    /**
     * Starts the connect loop. Calling again while running replaces the loop
     * (the previous session is stopped first). [filters] are re-subscribed
     * after every successful connect.
     */
    fun start(config: TransportConfig, filters: List<String>, scope: CoroutineScope) {
        val previousJob = job
        stop()
        val previousDisconnect = disconnectJob
        disconnectJob = null
        this.scope = scope
        job = scope.launch {
            previousJob?.join()
            previousDisconnect?.join()
            runLoop(config, filters)
        }
    }

    /** Graceful stop: cancels the loop, disconnects the transport, resets to [ConnectionState.DISCONNECTED]. */
    fun stop() {
        job?.cancel()
        job = null
        val activeScope = scope
        if (activeScope != null) {
            disconnectJob = activeScope.launch { transport.disconnect() }
        }
        scope = null
        lastFailure = null
        _lastFailureState.value = null
        if (stateMachine.state != ConnectionState.DISCONNECTED) {
            stateMachine.disconnectRequested()
            _state.value = stateMachine.state
        }
    }

    /** Stops reconnect work and completes transport cleanup before returning. */
    suspend fun stopAndDisconnect() {
        job?.cancelAndJoin()
        disconnectJob?.join()
        job = null
        scope = null
        disconnectJob = null
        resetState()
        transport.disconnect()
    }

    private fun resetState() {
        if (stateMachine.state != ConnectionState.DISCONNECTED) {
            stateMachine.disconnectRequested()
            _state.value = stateMachine.state
        }
        lastFailure = null
        _lastFailureState.value = null
    }

    private suspend fun runLoop(config: TransportConfig, filters: List<String>) {
        while (coroutineContext.isActive) {
            stateMachine.connectRequested()
            _state.value = stateMachine.state
            when (val outcome = transport.connect(config)) {
                is ConnectOutcome.Success -> {
                    lastFailure = null
                    _lastFailureState.value = null
                    stateMachine.connected()
                    _state.value = stateMachine.state
                    if (!transport.subscribe(filters)) {
                        // Broker accepted the connection but rejected the subscribe.
                        transport.disconnect()
                        enterBackoff()
                        continue
                    }
                    // Stay connected until the transport drops unexpectedly.
                    transport.connectionLost.firstOrNull()
                    // Close the old socket before the next attempt. This keeps
                    // a stale Paho session from racing the reconnect.
                    transport.disconnect()
                    enterBackoff()
                }
                is ConnectOutcome.Failure -> {
                    lastFailure = outcome.reason
                    _lastFailureState.value = outcome.reason
                    enterBackoff()
                }
            }
        }
    }

    private suspend fun enterBackoff() {
        stateMachine.connectFailed()
        _state.value = stateMachine.state
        val backoffMs = stateMachine.currentBackoffDelayMs() ?: FALLBACK_BACKOFF_MS
        delay(backoffMs)
        stateMachine.backoffElapsed()
        _state.value = stateMachine.state
    }

    private companion object {
        const val FALLBACK_BACKOFF_MS = 5_000L
    }
}