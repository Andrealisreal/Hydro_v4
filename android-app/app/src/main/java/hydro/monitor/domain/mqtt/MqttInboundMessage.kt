package hydro.monitor.domain.mqtt

/**
 * One inbound publish. Payload is decoded as UTF-8 (the contract mandates JSON
 * UTF-8 payloads, docs/MQTT_PROTOCOL.md §4).
 */
data class MqttInboundMessage(
    val topic: String,
    val payload: String,
    val receivedAtMs: Long,
)