package hydro.monitor

import android.app.Application
import hydro.monitor.data.update.FileUpdateCatalogCache
import hydro.monitor.data.update.AppArtifactFileStore
import hydro.monitor.data.update.ArtifactDownloader
import hydro.monitor.data.update.ControllerUpdateClient
import hydro.monitor.data.update.ControllerUpdateRecoveryStoreFactory
import hydro.monitor.data.update.UrlConnectionArtifactHttpClient
import hydro.monitor.data.update.GitHubReleaseCatalogSource
import hydro.monitor.data.update.ManifestSignatureVerifier
import hydro.monitor.data.update.Base64EcPublicKeyProvider
import hydro.monitor.data.profile.ProfileRepositoryFactory
import hydro.monitor.data.event.EventHistoryRepositoryFactory
import hydro.monitor.data.telemetry.TelemetryHistoryRepositoryFactory
import hydro.monitor.domain.connection.MqttConnectionManager
import hydro.monitor.mqtt.PahoMqttTransport
import java.io.File

/** Application container that keeps the MQTT owner alive across activity recreation. */
class HydroApplication : Application() {
    lateinit var runtime: HydroMonitorRuntime
        private set

    override fun onCreate() {
        super.onCreate()
        val updateCache = FileUpdateCatalogCache(File(filesDir, "updates/catalog"))
        val updateSource = GitHubReleaseCatalogSource(
            httpClient = hydro.monitor.data.update.UrlConnectionTextHttpClient(),
            verifier = ManifestSignatureVerifier(
                Base64EcPublicKeyProvider(BuildConfig.HYDRO_UPDATE_PUBLIC_KEY),
            ),
            cache = updateCache,
        )
        val artifactDirectory = File(filesDir, "updates/artifacts")
        runtime = HydroMonitorRuntime(
            profileRepository = ProfileRepositoryFactory.create(this),
            eventHistoryRepository = EventHistoryRepositoryFactory.create(this),
            telemetryHistoryRepository = TelemetryHistoryRepositoryFactory.create(this),
            connectionManager = MqttConnectionManager(PahoMqttTransport()),
            updateCatalogSource = updateSource,
            installedAppVersionCode = BuildConfig.VERSION_CODE,
            artifactDownloader = ArtifactDownloader(UrlConnectionArtifactHttpClient(), AppArtifactFileStore(artifactDirectory)),
            controllerUpdateClientFactory = { ip ->
                ControllerUpdateClient(hydro.monitor.data.update.UrlConnectionControllerTransport(ip))
            },
            updatesDirectory = artifactDirectory,
            controllerUpdateRecoveryStore = ControllerUpdateRecoveryStoreFactory.create(this),
        )
    }
}