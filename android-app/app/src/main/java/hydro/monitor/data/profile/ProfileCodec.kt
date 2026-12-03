package hydro.monitor.data.profile

import hydro.monitor.domain.profile.ConnectionProfile

/**
 * Maps [ConnectionProfile] to/from flat string preferences. Pure and unit-tested
 * on the JVM; [DataStoreProfileRepository] applies the values under its own
 * prefixed keys. Missing or corrupt fields decode to null (no profile) rather
 * than crashing; keep-alive falls back to the contract default. TLS is not a
 * preference: the transport is always MQTT over TLS.
 */
object ProfileCodec {

    const val KEY_HOST = "host"
    const val KEY_PORT = "port"
    const val KEY_USERNAME = "username"
    const val KEY_ROOT_TOPIC = "root_topic"
    const val KEY_DEVICE_ID = "device_id"
    const val KEY_CLIENT_ID = "client_id"
    const val KEY_KEEP_ALIVE = "keep_alive"

    fun keys(): List<String> = listOf(
        KEY_HOST,
        KEY_PORT,
        KEY_USERNAME,
        KEY_ROOT_TOPIC,
        KEY_DEVICE_ID,
        KEY_CLIENT_ID,
        KEY_KEEP_ALIVE,
    )

    fun encode(profile: ConnectionProfile): Map<String, String> = mapOf(
        KEY_HOST to profile.host,
        KEY_PORT to profile.port.toString(),
        KEY_USERNAME to profile.username,
        KEY_ROOT_TOPIC to profile.rootTopic,
        KEY_DEVICE_ID to profile.deviceId,
        KEY_CLIENT_ID to profile.clientId,
        KEY_KEEP_ALIVE to profile.keepAliveSeconds.toString(),
    )

    fun decode(values: Map<String, String>): ConnectionProfile? {
        val host = values[KEY_HOST]?.takeIf { it.isNotEmpty() } ?: return null
        val port = values[KEY_PORT]?.toIntOrNull() ?: return null
        val username = values[KEY_USERNAME]?.takeIf { it.isNotEmpty() } ?: return null
        val rootTopic = values[KEY_ROOT_TOPIC]?.takeIf { it.isNotEmpty() } ?: return null
        val deviceId = values[KEY_DEVICE_ID]?.takeIf { it.isNotEmpty() } ?: return null
        val clientId = values[KEY_CLIENT_ID]?.takeIf { it.isNotEmpty() } ?: return null
        val keepAlive = values[KEY_KEEP_ALIVE]?.toIntOrNull() ?: ConnectionProfile.DEFAULT_KEEP_ALIVE_SECONDS
        return ConnectionProfile(
            host = host,
            port = port,
            username = username,
            rootTopic = rootTopic,
            deviceId = deviceId,
            clientId = clientId,
            keepAliveSeconds = keepAlive,
        )
    }
}
