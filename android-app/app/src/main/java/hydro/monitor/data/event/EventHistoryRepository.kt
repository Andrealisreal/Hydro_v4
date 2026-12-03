package hydro.monitor.data.event

import androidx.datastore.core.DataStore
import androidx.datastore.preferences.core.Preferences
import androidx.datastore.preferences.core.edit
import androidx.datastore.preferences.core.stringPreferencesKey
import hydro.monitor.domain.model.HydroEvent
import kotlinx.coroutines.flow.Flow
import kotlinx.coroutines.flow.map
import kotlinx.serialization.builtins.ListSerializer
import kotlinx.serialization.json.Json

/** Persistent bounded history of received ESP32 events. */
interface EventHistoryRepository {
    val events: Flow<List<HydroEvent>>

    suspend fun save(events: List<HydroEvent>)
}

/** Preferences DataStore implementation of the bounded event history. */
class DataStoreEventHistoryRepository(
    private val dataStore: DataStore<Preferences>,
) : EventHistoryRepository {
    override val events: Flow<List<HydroEvent>> = dataStore.data.map { preferences ->
        val encoded = preferences[KEY_EVENTS] ?: return@map emptyList()
        runCatching { json.decodeFromString(ListSerializer(HydroEvent.serializer()), encoded) }
            .getOrDefault(emptyList())
            .take(MAX_EVENTS)
    }

    override suspend fun save(events: List<HydroEvent>) {
        val bounded = events.take(MAX_EVENTS)
        dataStore.edit { preferences ->
            preferences[KEY_EVENTS] = json.encodeToString(ListSerializer(HydroEvent.serializer()), bounded)
        }
    }

    private companion object {
        const val MAX_EVENTS = 100
        val KEY_EVENTS = stringPreferencesKey("event_history.json")
        val json = Json {
            ignoreUnknownKeys = true
            explicitNulls = false
        }
    }
}