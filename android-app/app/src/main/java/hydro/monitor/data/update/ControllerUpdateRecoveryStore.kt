package hydro.monitor.data.update

import android.content.Context
import androidx.datastore.core.DataStore
import androidx.datastore.preferences.core.Preferences
import androidx.datastore.preferences.core.edit
import androidx.datastore.preferences.core.longPreferencesKey
import androidx.datastore.preferences.preferencesDataStore
import androidx.datastore.preferences.core.stringPreferencesKey
import hydro.monitor.domain.update.ControllerUpdateRecoveryPhase
import hydro.monitor.domain.update.PendingControllerUpdate
import kotlinx.coroutines.flow.first

/** Persistence boundary for a non-secret local controller update checkpoint. */
interface ControllerUpdateRecoveryStore {
    suspend fun load(): PendingControllerUpdate?

    suspend fun save(checkpoint: PendingControllerUpdate)

    suspend fun clear()
}

/** DataStore implementation whose single edit atomically replaces the checkpoint. */
class DataStoreControllerUpdateRecoveryStore(
    private val dataStore: DataStore<Preferences>,
) : ControllerUpdateRecoveryStore {
    override suspend fun load(): PendingControllerUpdate? {
        val preferences = dataStore.data.first()
        val checkpoint = decode(preferences)
        if (checkpoint == null && preferences.asMap().keys.any { it.name.startsWith(KEY_PREFIX) }) {
            clear()
        }
        return checkpoint
    }

    override suspend fun save(checkpoint: PendingControllerUpdate) {
        dataStore.edit { preferences ->
            preferences[KEY_PHASE] = checkpoint.phase.name
            preferences[KEY_HOST] = checkpoint.host
            if (checkpoint.sessionId == null) {
                preferences.remove(KEY_SESSION_ID)
            } else {
                preferences[KEY_SESSION_ID] = checkpoint.sessionId
            }
            preferences[KEY_TARGET_FIRMWARE] = checkpoint.targetFirmwareVersion
            preferences[KEY_TARGET_WEB] = checkpoint.targetWebVersion
            preferences[KEY_ARTIFACT_NAME] = checkpoint.artifactName
            preferences[KEY_ARTIFACT_SHA256] = checkpoint.artifactSha256
            preferences[KEY_ARTIFACT_SIZE] = checkpoint.artifactSize
            preferences[KEY_EXPIRES_AT] = checkpoint.expiresAtEpochMs
        }
    }

    override suspend fun clear() {
        dataStore.edit { preferences ->
            preferences.remove(KEY_PHASE)
            preferences.remove(KEY_HOST)
            preferences.remove(KEY_SESSION_ID)
            preferences.remove(KEY_TARGET_FIRMWARE)
            preferences.remove(KEY_TARGET_WEB)
            preferences.remove(KEY_ARTIFACT_NAME)
            preferences.remove(KEY_ARTIFACT_SHA256)
            preferences.remove(KEY_ARTIFACT_SIZE)
            preferences.remove(KEY_EXPIRES_AT)
        }
    }

    private fun decode(preferences: Preferences): PendingControllerUpdate? {
        val phase = runCatching {
            preferences[KEY_PHASE]?.let(ControllerUpdateRecoveryPhase::valueOf)
        }.getOrNull() ?: return null
        val host = preferences[KEY_HOST].orEmpty()
        val targetFirmware = preferences[KEY_TARGET_FIRMWARE].orEmpty()
        val targetWeb = preferences[KEY_TARGET_WEB].orEmpty()
        val artifactName = preferences[KEY_ARTIFACT_NAME].orEmpty()
        val artifactSha256 = preferences[KEY_ARTIFACT_SHA256].orEmpty()
        val artifactSize = preferences[KEY_ARTIFACT_SIZE] ?: return null
        val expiresAt = preferences[KEY_EXPIRES_AT] ?: return null
        val sessionId = preferences[KEY_SESSION_ID]

        if (host.isBlank() || targetFirmware.isBlank() || targetWeb.isBlank() ||
            artifactName.isBlank() || artifactSha256.isBlank() || artifactSize < 0L || expiresAt <= 0L
        ) {
            return null
        }
        if (phase == ControllerUpdateRecoveryPhase.SESSION_OPEN && sessionId.isNullOrBlank()) {
            return null
        }
        if (phase == ControllerUpdateRecoveryPhase.WAITING_FOR_REBOOT && sessionId != null) {
            return null
        }
        return PendingControllerUpdate(
            phase = phase,
            host = host,
            sessionId = sessionId,
            targetFirmwareVersion = targetFirmware,
            targetWebVersion = targetWeb,
            artifactName = artifactName,
            artifactSha256 = artifactSha256,
            artifactSize = artifactSize,
            expiresAtEpochMs = expiresAt,
        )
    }

    private companion object {
        const val KEY_PREFIX = "controller_update."
        val KEY_PHASE = stringPreferencesKey("controller_update.phase")
        val KEY_HOST = stringPreferencesKey("controller_update.host")
        val KEY_SESSION_ID = stringPreferencesKey("controller_update.session_id")
        val KEY_TARGET_FIRMWARE = stringPreferencesKey("controller_update.target_firmware")
        val KEY_TARGET_WEB = stringPreferencesKey("controller_update.target_web")
        val KEY_ARTIFACT_NAME = stringPreferencesKey("controller_update.artifact_name")
        val KEY_ARTIFACT_SHA256 = stringPreferencesKey("controller_update.artifact_sha256")
        val KEY_ARTIFACT_SIZE = longPreferencesKey("controller_update.artifact_size")
        val KEY_EXPIRES_AT = longPreferencesKey("controller_update.expires_at")
    }
}

val Context.hydroControllerUpdateRecoveryDataStore by preferencesDataStore(
    name = "hydro_controller_update_recovery",
)

/** Creates the production recovery store for the application process. */
object ControllerUpdateRecoveryStoreFactory {
    fun create(context: Context): ControllerUpdateRecoveryStore =
        DataStoreControllerUpdateRecoveryStore(context.hydroControllerUpdateRecoveryDataStore)
}