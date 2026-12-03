package hydro.monitor.data.telemetry

import android.content.Context
import hydro.monitor.data.profile.hydroProfileDataStore

/** Creates the production telemetry history repository over the existing DataStore. */
object TelemetryHistoryRepositoryFactory {
    fun create(context: Context): TelemetryHistoryRepository =
        DataStoreTelemetryHistoryRepository(context.hydroProfileDataStore)
}