package hydro.monitor.domain.model

/**
 * Connection state of the MQTT transport as seen by the UI.
 * See docs/ARCHITECTURE.md section 4 for the transition diagram.
 */
enum class ConnectionState {
    DISCONNECTED,
    CONNECTING,
    CONNECTED,
    BACKOFF,
    ERROR,
}
