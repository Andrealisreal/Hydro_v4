package hydro.monitor.data.event

import androidx.datastore.preferences.core.PreferenceDataStoreFactory
import hydro.monitor.domain.model.HydroEvent
import kotlinx.coroutines.CoroutineScope
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.Job
import kotlinx.coroutines.flow.first
import kotlinx.coroutines.runBlocking
import org.junit.Rule
import org.junit.rules.TemporaryFolder
import kotlin.test.Test
import kotlin.test.assertEquals

class EventHistoryRepositoryTest {
    @get:Rule
    val tmp = TemporaryFolder()

    @Test
    fun `save keeps newest one hundred events`() = runBlocking {
        val repository = newRepository()
        repository.save((125L downTo 1L).map(::event))

        val saved = repository.events.first()
        assertEquals(100, saved.size)
        assertEquals(125L, saved.first().eventId)
        assertEquals(26L, saved.last().eventId)
    }

    @Test
    fun `saved history is readable from the persistent flow`() = runBlocking {
        val repository = newRepository()
        repository.save(listOf(event(42L)))

        assertEquals(listOf(42L), repository.events.first().map { it.eventId })
    }

    private fun event(id: Long) = HydroEvent(
        schemaVersion = 1,
        eventId = id,
        bootId = 10L,
        deviceId = "hydro-01",
        type = "light_on",
        local = "2026-11-27T12:00:00",
        timeReliable = true,
    )

    private fun newRepository(): DataStoreEventHistoryRepository =
        DataStoreEventHistoryRepository(store(tmp.newFile("events.preferences_pb")))

    private fun store(file: java.io.File) = PreferenceDataStoreFactory.create(
        scope = CoroutineScope(Job() + Dispatchers.IO),
        produceFile = { file },
    )
}