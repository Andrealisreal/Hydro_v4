package hydro.monitor.data.telemetry

import androidx.datastore.preferences.core.PreferenceDataStoreFactory
import hydro.monitor.domain.model.TelemetrySample
import kotlinx.coroutines.CoroutineScope
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.Job
import kotlinx.coroutines.flow.first
import kotlinx.coroutines.runBlocking
import org.junit.Rule
import org.junit.rules.TemporaryFolder
import kotlin.test.Test
import kotlin.test.assertEquals

class TelemetryHistoryRepositoryTest {
    @get:Rule
    val tmp = TemporaryFolder()

    @Test
    fun `append keeps one merged sample per minute and retains valid fields`() = runBlocking {
        val now = 48L * 60L * 60L * 1_000L
        val repository = newRepository { now }

        repository.append(TelemetrySample(now - 10_000L, liquidTemperatureC10 = 196), now)
        repository.append(TelemetrySample(now - 5_000L, airTemperatureC10 = 247, humidityCentiPercent = 5834), now)

        val saved = repository.samples.first()
        assertEquals(1, saved.size)
        assertEquals(196, saved.single().liquidTemperatureC10)
        assertEquals(247, saved.single().airTemperatureC10)
        assertEquals(5834, saved.single().humidityCentiPercent)
    }

    @Test
    fun `append ignores an older out of order point in the same minute`() = runBlocking {
        val now = 48L * 60L * 60L * 1_000L
        val repository = newRepository { now }

        repository.append(TelemetrySample(now - 5_000L, liquidTemperatureC10 = 200), now)
        repository.append(TelemetrySample(now - 10_000L, liquidTemperatureC10 = 100), now)

        assertEquals(listOf(200), repository.samples.first().map { it.liquidTemperatureC10 })
    }

    @Test
    fun `append removes old future and empty samples`() = runBlocking {
        val now = 10_000_000L
        val repository = newRepository { now }

        repository.append(TelemetrySample(now - TelemetrySample.RETENTION_MS - 1L, liquidTemperatureC10 = 1), now)
        repository.append(TelemetrySample(now + 1L, liquidTemperatureC10 = 2), now)
        repository.append(TelemetrySample(now, liquidTemperatureC10 = 3), now)

        assertEquals(listOf(3), repository.samples.first().map { it.liquidTemperatureC10 })
    }

    private fun newRepository(clock: () -> Long): DataStoreTelemetryHistoryRepository =
        DataStoreTelemetryHistoryRepository(store(tmp.newFile("telemetry.preferences_pb")), clock)

    private fun store(file: java.io.File) = PreferenceDataStoreFactory.create(
        scope = CoroutineScope(Job() + Dispatchers.IO),
        produceFile = { file },
    )
}