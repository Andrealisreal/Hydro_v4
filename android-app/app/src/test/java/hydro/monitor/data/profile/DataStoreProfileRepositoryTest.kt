package hydro.monitor.data.profile

import androidx.datastore.preferences.core.PreferenceDataStoreFactory
import hydro.monitor.domain.profile.ConnectionProfile
import kotlinx.coroutines.CoroutineScope
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.Job
import kotlinx.coroutines.flow.first
import kotlinx.coroutines.runBlocking
import org.junit.Rule
import org.junit.rules.TemporaryFolder
import kotlin.test.Test
import kotlin.test.assertEquals
import kotlin.test.assertFalse
import kotlin.test.assertNull
import kotlin.test.assertTrue

/**
 * JVM test of the DataStore repository: the store runs on a temp file via
 * androidx.datastore:datastore-preferences-core (no Android runtime needed);
 * the keystore cipher is replaced by a deterministic fake.
 */
class DataStoreProfileRepositoryTest {

    @get:Rule
    val tmp = TemporaryFolder()

    private object ReverseCipher : CredentialCipher {
        override fun encrypt(plain: String): String = plain.reversed()
        override fun decrypt(blob: String): String? = blob.reversed()
    }

    private val profile = ConnectionProfile(
        host = "m6.wqtt.ru",
        port = 21189,
        username = "hydro",
        rootTopic = "hydro/home",
        deviceId = "dev-01",
        clientId = "hydro-android-t3st0001",
    )

    @Test
    fun `save persists profile and encrypted password`() = runBlocking {
        val repo = newRepository()
        repo.save(profile, "secret-password")

        assertEquals(profile, repo.profile.first())
        assertTrue(repo.passwordPresent.first())
        assertEquals("secret-password", repo.loadPassword())
        // The blob on disk is not the plaintext password.
        assertFalse("secret-password" in readDiskContent())
    }

    @Test
    fun `save with null password keeps existing blob`() = runBlocking {
        val repo = newRepository()
        repo.save(profile, "first")
        repo.save(profile.copy(port = 21190), null)

        assertEquals(21190, repo.profile.first()?.port)
        assertEquals("first", repo.loadPassword())
    }

    @Test
    fun `save with new password replaces the blob`() = runBlocking {
        val repo = newRepository()
        repo.save(profile, "first")
        repo.save(profile, "second")

        assertEquals("second", repo.loadPassword())
    }

    @Test
    fun `empty store has no profile and no password`() = runBlocking {
        val repo = newRepository()
        assertNull(repo.profile.first())
        assertFalse(repo.passwordPresent.first())
        assertTrue(repo.backgroundMonitoringEnabled.first())
        assertTrue(repo.autoStartEnabled.first())
        assertTrue(repo.eventNotificationSettings.first().enabled)
        assertTrue(repo.eventNotificationSettings.first().pumpStarted)
        assertNull(repo.loadPassword())
    }

    @Test
    fun `monitoring settings persist independently from the profile`() = runBlocking {
        val repo = newRepository()
        repo.save(profile, "secret")

        repo.setBackgroundMonitoringEnabled(false)
        repo.setAutoStartEnabled(false)
        repo.setEventNotificationsEnabled(false)
        repo.setEventNotificationEnabled(hydro.monitor.domain.model.EventType.LIGHT_ON, false)

        assertFalse(repo.backgroundMonitoringEnabled.first())
        assertFalse(repo.autoStartEnabled.first())
        assertFalse(repo.eventNotificationSettings.first().enabled)
        assertFalse(repo.eventNotificationSettings.first().lightOn)
        assertEquals(profile, repo.profile.first())
        assertEquals("secret", repo.loadPassword())
    }

    @Test
    fun `clear removes profile and password`() = runBlocking {
        val repo = newRepository()
        repo.save(profile, "secret")
        repo.clear()

        assertNull(repo.profile.first())
        assertFalse(repo.passwordPresent.first())
        assertNull(repo.loadPassword())
    }

    private fun newRepository(): DataStoreProfileRepository {
        val file = tmp.newFile("prefs.preferences_pb")
        val scope = CoroutineScope(Job() + Dispatchers.IO)
        val store = PreferenceDataStoreFactory.create(scope = scope, produceFile = { file })
        return DataStoreProfileRepository(store, ReverseCipher)
    }

    private fun readDiskContent(): String {
        val file = tmp.root.listFiles()!!.single()
        return java.io.File(file.absolutePath).readText()
    }
}