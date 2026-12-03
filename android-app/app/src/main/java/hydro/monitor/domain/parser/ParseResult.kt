package hydro.monitor.domain.parser

import kotlinx.serialization.json.Json

/** Event/MQTT command schema supported by this release. */
const val SUPPORTED_SCHEMA_VERSION = 1

/** Latest HTTP/status schema supported by this release. Version 1 remains compatible. */
const val SUPPORTED_STATUS_SCHEMA_VERSION = 2

/** @return true for status snapshots supported by the current Android parser. */
fun isSupportedStatusSchemaVersion(version: Int): Boolean = version in 1..SUPPORTED_STATUS_SCHEMA_VERSION

/**
 * Shared JSON configuration: unknown fields must be ignored (forward
 * compatibility) and absent optional fields decode to their defaults.
 */
val DefaultJson: Json = Json {
    ignoreUnknownKeys = true
    explicitNulls = false
}

/** Outcome of parsing a wire payload. [Failure.reason] never contains secrets. */
sealed interface ParseResult<out T> {
    data class Success<T>(val value: T) : ParseResult<T>
    data class Failure(val reason: ParseFailure) : ParseResult<Nothing>
}

enum class ParseFailure {
    INVALID_JSON,
    NOT_AN_OBJECT,
    MISSING_SCHEMA_VERSION,
    INVALID_SCHEMA_VERSION,
    UNSUPPORTED_SCHEMA_VERSION,
    MISSING_EVENT_ID,
    MISSING_DEVICE_ID,
}
