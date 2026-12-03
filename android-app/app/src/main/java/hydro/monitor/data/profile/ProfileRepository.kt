package hydro.monitor.data.profile

import hydro.monitor.domain.profile.ConnectionProfile
import hydro.monitor.domain.model.EventType
import hydro.monitor.domain.notifications.EventNotificationSettings
import kotlinx.coroutines.flow.Flow

/**
 * Persistence of the connection profile. The password is stored encrypted via
 * [CredentialCipher]; plaintext never touches disk (docs/ARCHITECTURE.md §2,
 * DECISIONS.md: "пароль сохраняется через Android Keystore").
 */
interface ProfileRepository {
    val profile: Flow<ConnectionProfile?>

    /** True when an encrypted password blob exists (may be undecryptable after restore). */
    val passwordPresent: Flow<Boolean>

    /** Whether the application should keep the read-only MQTT monitor in the background. */
    val backgroundMonitoringEnabled: Flow<Boolean>

    /** Whether the background monitor should be started after the device boots. */
    val autoStartEnabled: Flow<Boolean>

    /** Master and per-event switches for ordinary MQTT event notifications. */
    val eventNotificationSettings: Flow<EventNotificationSettings>

    /** @param password null keeps the existing blob; non-null re-encrypts it. */
    suspend fun save(profile: ConnectionProfile, password: String?)

    /** @return decrypted password or null when no blob exists / the key was lost. */
    suspend fun loadPassword(): String?

    suspend fun setBackgroundMonitoringEnabled(enabled: Boolean)

    suspend fun setAutoStartEnabled(enabled: Boolean)

    suspend fun setEventNotificationsEnabled(enabled: Boolean)

    suspend fun setEventNotificationEnabled(eventType: EventType, enabled: Boolean)

    suspend fun clear()
}
