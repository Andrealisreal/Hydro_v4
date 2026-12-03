package hydro.monitor.data.update

import androidx.datastore.preferences.core.PreferenceDataStoreFactory
import androidx.datastore.preferences.core.edit
import androidx.datastore.preferences.core.longPreferencesKey
import androidx.datastore.preferences.core.stringPreferencesKey
import hydro.monitor.domain.update.ControllerUpdateRecoveryPhase
import hydro.monitor.domain.update.PendingControllerUpdate
import kotlinx.coroutines.CoroutineScope
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.Job
import kotlinx.coroutines.runBlocking
import org.junit.Rule
import org.junit.rules.TemporaryFolder
import kotlin.test.Test
import kotlin.test.assertEquals
import kotlin.test.assertFalse
import kotlin.test.assertNull

class ControllerUpdateRecoveryStoreTest {
    @get:Rule
    val tmp = TemporaryFolder()

    @Test
    fun `session checkpoint persists without secrets`() = runBlocking {
        val file = tmp.newFile("controller-update.preferences_pb")
        val store = newStore(file)
        store.save(checkpoint())

        val restored = store.load()

        assertEquals(checkpoint(), restored)
        val disk = file.readText()
        assertFalse("123456" in disk)
        assertFalse("canonical manifest" in disk)
        assertFalse("signature" in disk)
    }

    @Test
    fun `waiting checkpoint removes session id atomically`() = runBlocking {
        val file = tmp.newFile("controller-update.preferences_pb")
        val store = newStore(file)
        store.save(checkpoint())

        store.save(checkpoint().waitingForReboot(3_000L))

        val restored = store.load()
        assertEquals(ControllerUpdateRecoveryPhase.WAITING_FOR_REBOOT, restored?.phase)
        assertNull(restored?.sessionId)
        assertEquals(3_000L, restored?.expiresAtEpochMs)
    }

    @Test
    fun `clear removes recovery checkpoint`() = runBlocking {
        val store = newStore(tmp.newFile("controller-update.preferences_pb"))
        store.save(checkpoint())

        store.clear()

        assertNull(store.load())
    }

    @Test
    fun `malformed checkpoint is ignored`() = runBlocking {
        val dataStore = PreferenceDataStoreFactory.create(
            scope = CoroutineScope(Job() + Dispatchers.IO),
            produceFile = { tmp.newFile("malformed.preferences_pb") },
        )
        dataStore.edit { preferences ->
            preferences[stringPreferencesKey("controller_update.phase")] = "SESSION_OPEN"
            preferences[stringPreferencesKey("controller_update.host")] = "192.168.31.180"
            preferences[stringPreferencesKey("controller_update.target_firmware")] = "0.1.2"
            preferences[stringPreferencesKey("controller_update.target_web")] = "0.2.1"
            preferences[stringPreferencesKey("controller_update.artifact_name")] = "firmware.bin"
            preferences[stringPreferencesKey("controller_update.artifact_sha256")] = "a".repeat(64)
            preferences[longPreferencesKey("controller_update.artifact_size")] = 100L
            preferences[longPreferencesKey("controller_update.expires_at")] = 2_000L
            // SESSION_OPEN without a session id is not actionable and must not be recovered.
        }

        val store = DataStoreControllerUpdateRecoveryStore(dataStore)
        assertNull(store.load())
        assertNull(store.load())
    }

    @Test
    fun `waiting checkpoint with session id is ignored`() = runBlocking {
        val store = newStore(tmp.newFile("waiting-with-session.preferences_pb"))
        store.save(checkpoint())
        store.save(checkpoint().copy(phase = ControllerUpdateRecoveryPhase.WAITING_FOR_REBOOT))

        assertNull(store.load())
    }

    private fun checkpoint() = PendingControllerUpdate(
        phase = ControllerUpdateRecoveryPhase.SESSION_OPEN,
        host = "192.168.31.180",
        sessionId = "session-1",
        targetFirmwareVersion = "0.1.2",
        targetWebVersion = "0.2.1",
        artifactName = "hydro-esp32.bin",
        artifactSha256 = "a".repeat(64),
        artifactSize = 1_324_944L,
        expiresAtEpochMs = 2_000L,
    )

    private fun newStore(file: java.io.File) = DataStoreControllerUpdateRecoveryStore(
        PreferenceDataStoreFactory.create(
            scope = CoroutineScope(Job() + Dispatchers.IO),
            produceFile = { file },
        ),
    )
}