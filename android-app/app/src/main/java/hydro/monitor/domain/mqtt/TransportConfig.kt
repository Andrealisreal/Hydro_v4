package hydro.monitor.domain.mqtt

/**
 * Everything the transport needs for one connect attempt. Built from a
 * [hydro.monitor.domain.profile.ConnectionProfile] plus the decrypted password.
 * The URI scheme is fixed to MQTT over TLS by the transport adapter.
 */
data class TransportConfig(
    val host: String,
    val port: Int,
    val username: String,
    val password: String,
    val clientId: String,
    val keepAliveSeconds: Int = 30,
)