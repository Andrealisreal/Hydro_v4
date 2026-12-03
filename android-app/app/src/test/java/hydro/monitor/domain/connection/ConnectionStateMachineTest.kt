package hydro.monitor.domain.connection

import hydro.monitor.domain.model.ConnectionState
import kotlin.test.Test
import kotlin.test.assertEquals
import kotlin.test.assertNull

class ConnectionStateMachineTest {

    @Test
    fun `happy path reaches CONNECTED and resets backoff on success`() {
        val machine = ConnectionStateMachine()

        machine.connectRequested()
        assertEquals(ConnectionState.CONNECTING, machine.state)

        machine.connectFailed()
        assertEquals(ConnectionState.BACKOFF, machine.state)
        assertEquals(5_000L, machine.currentBackoffDelayMs())

        machine.backoffElapsed()
        assertEquals(ConnectionState.CONNECTING, machine.state)

        machine.connected()
        assertEquals(ConnectionState.CONNECTED, machine.state)
        assertNull(machine.currentBackoffDelayMs())
    }

    @Test
    fun `connectFailed from CONNECTED goes to BACKOFF`() {
        val machine = ConnectionStateMachine()
        machine.connectRequested()
        machine.connected()
        machine.connectFailed()
        assertEquals(ConnectionState.BACKOFF, machine.state)
        assertEquals(5_000L, machine.currentBackoffDelayMs())
    }

    @Test
    fun `backoff grows over attempts and caps`() {
        val machine = ConnectionStateMachine()
        machine.connectRequested()
        machine.connectFailed()
        machine.backoffElapsed()
        machine.connectFailed()
        assertEquals(10_000L, machine.currentBackoffDelayMs())
        repeat(10) {
            machine.backoffElapsed()
            machine.connectFailed()
        }
        assertEquals(30_000L, machine.currentBackoffDelayMs())
    }

    @Test
    fun `manual retry while in BACKOFF returns to CONNECTING`() {
        val machine = ConnectionStateMachine()
        machine.connectRequested()
        machine.connectFailed()
        machine.connectRequested()
        assertEquals(ConnectionState.CONNECTING, machine.state)
    }

    @Test
    fun `backoffElapsed outside BACKOFF is a no-op`() {
        val machine = ConnectionStateMachine()
        assertEquals(ConnectionState.DISCONNECTED, machine.state)
        machine.backoffElapsed()
        assertEquals(ConnectionState.DISCONNECTED, machine.state)

        machine.connectRequested()
        machine.backoffElapsed()
        assertEquals(ConnectionState.CONNECTING, machine.state)
    }

    @Test
    fun `disconnectRequested resets backoff`() {
        val machine = ConnectionStateMachine()
        machine.connectRequested()
        machine.connectFailed()
        machine.disconnectRequested()
        assertEquals(ConnectionState.DISCONNECTED, machine.state)
        assertNull(machine.currentBackoffDelayMs())
    }

    @Test
    fun `error moves to ERROR regardless of previous state`() {
        val machine = ConnectionStateMachine()
        machine.connectRequested()
        machine.error()
        assertEquals(ConnectionState.ERROR, machine.state)
        assertNull(machine.currentBackoffDelayMs())
    }

    @Test
    fun `connect from ERROR restarts cleanly`() {
        val machine = ConnectionStateMachine()
        machine.error()
        machine.connectRequested()
        assertEquals(ConnectionState.CONNECTING, machine.state)
    }
}