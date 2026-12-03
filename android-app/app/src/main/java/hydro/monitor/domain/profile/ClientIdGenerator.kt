package hydro.monitor.domain.profile

import kotlin.random.Random

/**
 * Unique MQTT client id per install (docs/MQTT_PROTOCOL.md §1:
 * "hydro-android-<random>"). Generated once, persisted in the profile and
 * reused across reconnects so the broker does not see a new client each time.
 */
object ClientIdGenerator {
    const val PREFIX = "hydro-android-"
    private const val HEX_CHARS = "0123456789abcdef"
    private const val TOKEN_LENGTH = 8

    /** 8 hex chars = 32 bits of entropy; collisions are practically impossible for one install. */
    fun generate(random: Random = Random.Default): String =
        PREFIX + (0 until TOKEN_LENGTH).joinToString("") { HEX_CHARS[random.nextInt(HEX_CHARS.length)].toString() }
}
