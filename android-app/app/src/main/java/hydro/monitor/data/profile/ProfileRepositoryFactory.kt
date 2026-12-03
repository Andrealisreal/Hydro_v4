package hydro.monitor.data.profile

import android.content.Context
import androidx.datastore.preferences.preferencesDataStore

val Context.hydroProfileDataStore by preferencesDataStore(name = "hydro_profile")

/** Creates the production profile repository for the application process. */
object ProfileRepositoryFactory {
    fun create(context: Context): ProfileRepository =
        DataStoreProfileRepository(
            dataStore = context.hydroProfileDataStore,
            cipher = AndroidKeystoreCredentialCipher(),
        )
}