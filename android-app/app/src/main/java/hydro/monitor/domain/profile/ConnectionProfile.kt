package hydro.monitor.domain.profile

/**
 * Open connection settings of one install (docs/ARCHITECTURE.md, "data" layer).
 *
 * The MQTT password is deliberately NOT part of this class: it lives in the
 * platform keystore, encrypted, and is injected separately at connect time.
 * The transport is always MQTT over TLS; insecure TCP is not a profile option.
 */
data class ConnectionProfile(
    val host: String,
    val port: Int,
    val username: String,
    val rootTopic: String,
    val deviceId: String,
    val clientId: String,
    val keepAliveSeconds: Int = DEFAULT_KEEP_ALIVE_SECONDS,
) {
    companion object {
        /** Contract keep-alive (docs/MQTT_PROTOCOL.md §1). */
        const val DEFAULT_KEEP_ALIVE_SECONDS = 30
    }
}
