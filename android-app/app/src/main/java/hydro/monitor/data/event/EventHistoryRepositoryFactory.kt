package hydro.monitor.data.event

import android.content.Context
import hydro.monitor.data.profile.hydroProfileDataStore

/** Creates the event history repository over the app's existing preferences store. */
object EventHistoryRepositoryFactory {
    fun create(context: Context): EventHistoryRepository =
        DataStoreEventHistoryRepository(context.hydroProfileDataStore)
}