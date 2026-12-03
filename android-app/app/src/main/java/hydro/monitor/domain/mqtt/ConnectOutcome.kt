package hydro.monitor.domain.mqtt

/** Result of one connect attempt. Failure carries a stable code, never secrets. */
sealed interface ConnectOutcome {
    object Success : ConnectOutcome
    data class Failure(val reason: ConnectFailure, val detail: String) : ConnectOutcome
}

/**
 * Stable failure categories shown to the user. The transport adapter (mqtt
 * layer) maps library exceptions to these codes; the UI never parses raw
 * exception text.
 */
enum class ConnectFailure {
    /** Bad user name / password or not authorized by the broker. */
    AUTH_FAILED,
    /** Certificate or TLS handshake failure. */
    TLS_ERROR,
    /** Connect or broker response timeout. */
    TIMEOUT,
    /** Host unknown, connection refused or no route. */
    UNREACHABLE,
    /** Broker rejected the connection with server-unavailable. */
    SERVER_UNAVAILABLE,
    /** Rejected client id / protocol version. */
    INVALID_CONFIG,
    /** Anything else. */
    TRANSPORT,
}