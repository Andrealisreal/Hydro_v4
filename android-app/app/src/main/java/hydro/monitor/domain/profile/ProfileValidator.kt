package hydro.monitor.domain.profile

/**
 * Validates a profile before it is persisted or used for a connect attempt.
 * Errors are stable codes so the UI maps them to localized messages without
 * parsing strings. Pure logic, unit-tested on the host.
 */
object ProfileValidator {

    fun validate(profile: ConnectionProfile, passwordProvided: Boolean): ProfileValidation {
        val errors = mutableListOf<ProfileError>()
        if (profile.host.isBlank()) errors += ProfileError.HOST_BLANK
        if (profile.port !in 1..65535) errors += ProfileError.PORT_OUT_OF_RANGE
        if (profile.username.isBlank()) errors += ProfileError.USERNAME_BLANK
        if (!isValidTopicPath(profile.rootTopic)) errors += ProfileError.ROOT_TOPIC_INVALID
        if (!isValidTopicSegment(profile.deviceId)) errors += ProfileError.DEVICE_ID_INVALID
        if (!isValidClientId(profile.clientId)) errors += ProfileError.CLIENT_ID_INVALID
        if (!passwordProvided) errors += ProfileError.PASSWORD_EMPTY
        return if (errors.isEmpty()) ProfileValidation.Valid else ProfileValidation.Invalid(errors.toSet())
    }

    /** Topic path: non-blank, segments separated by '/', no wildcards, no empty segments. */
    fun isValidTopicPath(topic: String): Boolean {
        if (topic.isBlank()) return false
        if ('+' in topic || '#' in topic) return false
        return topic.split('/').all { it.isNotBlank() }
    }

    /** Single MQTT topic segment (e.g. device id): non-blank, no '/', no wildcards. */
    fun isValidTopicSegment(segment: String): Boolean =
        segment.isNotBlank() && '/' !in segment && '+' !in segment && '#' !in segment

    /**
     * MQTT 3.1.1 client id: printable ASCII, no spaces; length capped for sanity.
     * Our generated ids ("hydro-android-<hex>") always pass.
     */
    fun isValidClientId(clientId: String): Boolean =
        clientId.isNotBlank() &&
            clientId.length <= MAX_CLIENT_ID_LENGTH &&
            clientId.all { it in 'a'..'z' || it in 'A'..'Z' || it in '0'..'9' || it == '-' || it == '_' }

    private const val MAX_CLIENT_ID_LENGTH = 64
}

sealed interface ProfileValidation {
    object Valid : ProfileValidation
    data class Invalid(val errors: Set<ProfileError>) : ProfileValidation
}

enum class ProfileError {
    HOST_BLANK,
    PORT_OUT_OF_RANGE,
    USERNAME_BLANK,
    ROOT_TOPIC_INVALID,
    DEVICE_ID_INVALID,
    CLIENT_ID_INVALID,
    PASSWORD_EMPTY,
}
