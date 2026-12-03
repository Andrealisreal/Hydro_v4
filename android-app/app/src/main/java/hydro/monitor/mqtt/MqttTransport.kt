package hydro.monitor.mqtt

import hydro.monitor.domain.mqtt.ConnectOutcome
import hydro.monitor.domain.mqtt.MqttInboundMessage
import hydro.monitor.domain.mqtt.TransportConfig
import kotlinx.coroutines.flow.Flow

/**
 * Replaceable MQTT adapter (docs/ARCHITECTURE.md, "mqtt" layer). Implementations
 * wrap a concrete library; unit tests use fakes and never need a broker. The
 * first release is strictly read-only: subscribing is supported, publishing is
 * not exposed at all.
 */
interface MqttTransport {

    /** Inbound publishes after a successful subscribe. */
    val messages: Flow<MqttInboundMessage>

    /** Emitted when an established connection drops unexpectedly (used for backoff reconnect). */
    val connectionLost: Flow<Unit>

    /** @return [ConnectOutcome] with a stable failure code; connect executeds its own timeout. */
    suspend fun connect(config: TransportConfig): ConnectOutcome

    /** @return false when the broker rejected the subscribe (no exception escapes). */
    suspend fun subscribe(filters: List<String>): Boolean

    /** Graceful disconnect; safe to call when not connected. */
    suspend fun disconnect()
}