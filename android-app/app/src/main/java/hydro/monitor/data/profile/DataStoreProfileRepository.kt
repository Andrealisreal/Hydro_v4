package hydro.monitor.data.profile

import androidx.datastore.core.DataStore
import androidx.datastore.preferences.core.Preferences
import androidx.datastore.preferences.core.edit
import androidx.datastore.preferences.core.stringPreferencesKey
import hydro.monitor.domain.profile.ConnectionProfile
import hydro.monitor.domain.model.EventType
import hydro.monitor.domain.notifications.EventNotificationSettings
import kotlinx.coroutines.flow.Flow
import kotlinx.coroutines.flow.first
import kotlinx.coroutines.flow.map

/**
 * Preferences DataStore profile storage (DECISIONS.md: "профиль подключения —
 * DataStore + Keystore"). The password exists on disk only as an encrypted blob
 * produced by [CredentialCipher].
 *
 * The DataStore instance is injected so tests run against a JVM store on a temp
 * file (androidx.datastore:datastore-preferences-core), with a fake cipher.
 */
class DataStoreProfileRepository(
    private val dataStore: DataStore<Preferences>,
    private val cipher: CredentialCipher,
) : ProfileRepository {

    override val profile: Flow<ConnectionProfile?> =
        dataStore.data.map { prefs -> ProfileCodec.decode(profileFields(prefs)) }

    override val passwordPresent: Flow<Boolean> =
        dataStore.data.map { prefs -> prefs[KEY_PASSWORD_BLOB] != null }

    override val backgroundMonitoringEnabled: Flow<Boolean> =
        dataStore.data.map { prefs -> prefs[KEY_BACKGROUND_MONITORING] ?: true }

    override val autoStartEnabled: Flow<Boolean> =
        dataStore.data.map { prefs -> prefs[KEY_AUTO_START] ?: true }

    override val eventNotificationSettings: Flow<EventNotificationSettings> =
        dataStore.data.map { prefs ->
            EventNotificationSettings(
                enabled = prefs[KEY_EVENT_NOTIFICATIONS] ?: true,
                pumpStarted = prefs[KEY_EVENT_PUMP_STARTED] ?: true,
                pumpStopped = prefs[KEY_EVENT_PUMP_STOPPED] ?: true,
                lightOn = prefs[KEY_EVENT_LIGHT_ON] ?: true,
                lightOff = prefs[KEY_EVENT_LIGHT_OFF] ?: true,
                heaterOn = prefs[KEY_EVENT_HEATER_ON] ?: true,
                heaterOff = prefs[KEY_EVENT_HEATER_OFF] ?: true,
                compressorOn = prefs[KEY_EVENT_COMPRESSOR_ON] ?: true,
                compressorOff = prefs[KEY_EVENT_COMPRESSOR_OFF] ?: true,
            )
        }

    override suspend fun save(profile: ConnectionProfile, password: String?) {
        dataStore.edit { prefs ->
            ProfileCodec.encode(profile).forEach { (key, value) ->
                prefs[stringPreferencesKey(KEY_PREFIX + key)] = value
            }
            if (password != null) {
                prefs[KEY_PASSWORD_BLOB] = cipher.encrypt(password)
            }
        }
    }

    override suspend fun loadPassword(): String? {
        val blob = dataStore.data.first()[KEY_PASSWORD_BLOB] ?: return null
        return cipher.decrypt(blob)
    }

    override suspend fun setBackgroundMonitoringEnabled(enabled: Boolean) {
        dataStore.edit { prefs -> prefs[KEY_BACKGROUND_MONITORING] = enabled }
    }

    override suspend fun setAutoStartEnabled(enabled: Boolean) {
        dataStore.edit { prefs -> prefs[KEY_AUTO_START] = enabled }
    }

    override suspend fun setEventNotificationsEnabled(enabled: Boolean) {
        dataStore.edit { prefs -> prefs[KEY_EVENT_NOTIFICATIONS] = enabled }
    }

    override suspend fun setEventNotificationEnabled(eventType: EventType, enabled: Boolean) {
        dataStore.edit { prefs ->
            when (eventType) {
                EventType.PUMP_STARTED -> prefs[KEY_EVENT_PUMP_STARTED] = enabled
                EventType.PUMP_STOPPED -> prefs[KEY_EVENT_PUMP_STOPPED] = enabled
                EventType.LIGHT_ON -> prefs[KEY_EVENT_LIGHT_ON] = enabled
                EventType.LIGHT_OFF -> prefs[KEY_EVENT_LIGHT_OFF] = enabled
                EventType.HEATER_ON -> prefs[KEY_EVENT_HEATER_ON] = enabled
                EventType.HEATER_OFF -> prefs[KEY_EVENT_HEATER_OFF] = enabled
                EventType.COMPRESSOR_ON -> prefs[KEY_EVENT_COMPRESSOR_ON] = enabled
                EventType.COMPRESSOR_OFF -> prefs[KEY_EVENT_COMPRESSOR_OFF] = enabled
                EventType.PUMP_BLOCKED,
                EventType.UNKNOWN,
                -> Unit
            }
        }
    }

    override suspend fun clear() {
        dataStore.edit { it.clear() }
    }

    private fun profileFields(prefs: Preferences): Map<String, String> =
        ProfileCodec.keys()
            .associateWith { key -> prefs[stringPreferencesKey(KEY_PREFIX + key)] ?: "" }
            .filterValues { it.isNotEmpty() }

    private companion object {
        const val KEY_PREFIX = "profile."
        val KEY_PASSWORD_BLOB = stringPreferencesKey("profile.password_blob")
        val KEY_BACKGROUND_MONITORING = androidx.datastore.preferences.core.booleanPreferencesKey("monitor.background")
        val KEY_AUTO_START = androidx.datastore.preferences.core.booleanPreferencesKey("monitor.auto_start")
        val KEY_EVENT_NOTIFICATIONS = androidx.datastore.preferences.core.booleanPreferencesKey("monitor.event_notifications")
        val KEY_EVENT_PUMP_STARTED = androidx.datastore.preferences.core.booleanPreferencesKey("monitor.event.pump_started")
        val KEY_EVENT_PUMP_STOPPED = androidx.datastore.preferences.core.booleanPreferencesKey("monitor.event.pump_stopped")
        val KEY_EVENT_LIGHT_ON = androidx.datastore.preferences.core.booleanPreferencesKey("monitor.event.light_on")
        val KEY_EVENT_LIGHT_OFF = androidx.datastore.preferences.core.booleanPreferencesKey("monitor.event.light_off")
        val KEY_EVENT_HEATER_ON = androidx.datastore.preferences.core.booleanPreferencesKey("monitor.event.heater_on")
        val KEY_EVENT_HEATER_OFF = androidx.datastore.preferences.core.booleanPreferencesKey("monitor.event.heater_off")
        val KEY_EVENT_COMPRESSOR_ON = androidx.datastore.preferences.core.booleanPreferencesKey("monitor.event.compressor_on")
        val KEY_EVENT_COMPRESSOR_OFF = androidx.datastore.preferences.core.booleanPreferencesKey("monitor.event.compressor_off")
    }
}
