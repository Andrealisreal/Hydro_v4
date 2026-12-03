package hydro.monitor.domain.connection

import hydro.monitor.domain.model.ConnectionState

/**
 * Pure state machine for the MQTT connection lifecycle.
 *
 * ```
 * DISCONNECTED --connectRequested--> CONNECTING
 * CONNECTING   --connected-->        CONNECTED
 * CONNECTING   --connectFailed-->    BACKOFF
 * BACKOFF      --backoffElapsed-->   CONNECTING
 * BACKOFF      --connectRequested--> CONNECTING   (manual retry)
 * CONNECTED    --connectFailed-->    BACKOFF
 * any          --disconnectRequested--> DISCONNECTED
 * any          --error-->            ERROR
 * ```
 */
class ConnectionStateMachine(private val backoff: BackoffSchedule = BackoffSchedule()) {

    var state: ConnectionState = ConnectionState.DISCONNECTED
        private set

    private var failedAttempts = 0

    /** User pressed "Connect": starts an attempt from a resting state. */
    fun connectRequested() {
        if (state == ConnectionState.DISCONNECTED ||
            state == ConnectionState.ERROR ||
            state == ConnectionState.BACKOFF
        ) {
            state = ConnectionState.CONNECTING
        }
    }

    /** Transport reported a successful connection. */
    fun connected() {
        failedAttempts = 0
        state = ConnectionState.CONNECTED
    }

    /** Transport reported a failed connect attempt; schedules a backoff retry. */
    fun connectFailed() {
        failedAttempts += 1
        state = ConnectionState.BACKOFF
    }

    /** Backoff timer expired: retry now. */
    fun backoffElapsed() {
        if (state == ConnectionState.BACKOFF) {
            state = ConnectionState.CONNECTING
        }
    }

    /** User pressed "Disconnect" (or the session was closed). */
    fun disconnectRequested() {
        failedAttempts = 0
        state = ConnectionState.DISCONNECTED
    }

    /** Unrecoverable failure (e.g. invalid configuration). */
    fun error() {
        failedAttempts = 0
        state = ConnectionState.ERROR
    }

    /** Current backoff delay, or null when not in [ConnectionState.BACKOFF]. */
    fun currentBackoffDelayMs(): Long? =
        if (state == ConnectionState.BACKOFF) backoff.delayForAttempt(failedAttempts) else null
}
