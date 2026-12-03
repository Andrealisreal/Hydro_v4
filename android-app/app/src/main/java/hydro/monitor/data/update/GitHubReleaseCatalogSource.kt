package hydro.monitor.data.update

import hydro.monitor.domain.parser.UpdateCatalogParseResult
import hydro.monitor.domain.parser.UpdateCatalogParser
import hydro.monitor.domain.update.AppUpdateInfo
import hydro.monitor.domain.update.ControllerUpdateInfo
import hydro.monitor.domain.update.UpdateCatalog
import hydro.monitor.domain.update.UpdateCatalogCache
import hydro.monitor.domain.update.UpdateCatalogResult
import hydro.monitor.domain.update.UpdateCatalogSource
import hydro.monitor.domain.update.UpdateChannel
import hydro.monitor.domain.update.UpdateCheckFailure
import hydro.monitor.domain.update.UpdateReleaseInfo
import hydro.monitor.domain.update.SemanticVersion
import kotlinx.serialization.SerialName
import kotlinx.serialization.Serializable
import kotlinx.serialization.SerializationException
import kotlinx.serialization.json.Json

@Serializable
data class GitHubRelease(
    @SerialName("tag_name") val tagName: String,
    @SerialName("draft") val draft: Boolean = false,
    @SerialName("prerelease") val prerelease: Boolean = false,
    @SerialName("published_at") val publishedAt: String? = null,
    @SerialName("body") val body: String? = null,
    @SerialName("assets") val assets: List<GitHubReleaseAsset> = emptyList(),
)

@Serializable
data class GitHubReleaseAsset(
    @SerialName("name") val name: String,
    @SerialName("browser_download_url") val browserDownloadUrl: String,
    @SerialName("size") val size: Long,
)

/** Reads public GitHub Releases and only exposes candidates with signed manifests. */
class GitHubReleaseCatalogSource(
    private val httpClient: TextHttpClient,
    private val verifier: ManifestSignatureVerifier,
    private val cache: UpdateCatalogCache? = null,
    private val owner: String = DEFAULT_OWNER,
    private val repository: String = DEFAULT_REPOSITORY,
    private val json: Json = GitHubJson,
    private val catalogParser: UpdateCatalogParser = UpdateCatalogParser(),
) : UpdateCatalogSource {
    override suspend fun load(channel: UpdateChannel): UpdateCatalogResult {
        when (verifier.keyConfigurationFailure()) {
            ManifestVerificationFailure.KEY_NOT_CONFIGURED ->
                return UpdateCatalogResult.Failure(UpdateCheckFailure.KEY_NOT_CONFIGURED)
            ManifestVerificationFailure.INVALID_PUBLIC_KEY ->
                return UpdateCatalogResult.Failure(UpdateCheckFailure.SIGNATURE_INVALID)
            null -> Unit
            else -> Unit
        }
        val endpoint = "https://api.github.com/repos/$owner/$repository/releases?per_page=100"
        val response = try {
            httpClient.get(endpoint)
        } catch (_: Exception) {
            return cache?.load(channel)?.let { UpdateCatalogResult.Success(it, fromCache = true) }
                ?: UpdateCatalogResult.Failure(UpdateCheckFailure.NETWORK)
        }
        val releases = try {
            json.decodeFromString<List<GitHubRelease>>(response.body)
        } catch (_: SerializationException) {
            return UpdateCatalogResult.Failure(UpdateCheckFailure.INVALID_CATALOG)
        }
        val eligible = releases.filter { release ->
            !release.draft && (channel == UpdateChannel.BETA || !release.prerelease)
        }

        val apps = mutableListOf<Pair<SemanticVersion, AppUpdateInfo>>()
        val controllers = mutableListOf<Pair<SemanticVersion, ControllerUpdateInfo>>()
        val history = mutableListOf<UpdateReleaseInfo>()
        var signatureFailure = false
        for (release in eligible) {
            val appVersion = release.tagName.removePrefix(APP_TAG_PREFIX)
                .takeIf { release.tagName.startsWith(APP_TAG_PREFIX) }
            if (appVersion != null) {
                verifyAppRelease(release, appVersion)?.let {
                    apps += SemanticVersion.parse(appVersion)!! to it
                    history += UpdateReleaseInfo("android", appVersion, release.tagName, it.releaseNotes, release.publishedAt)
                }
                    ?: run { signatureFailure = true }
            }
            val controllerVersion = release.tagName.removePrefix(CONTROLLER_TAG_PREFIX)
                .takeIf { release.tagName.startsWith(CONTROLLER_TAG_PREFIX) }
            if (controllerVersion != null) {
                verifyControllerRelease(release, controllerVersion)?.let {
                    controllers += SemanticVersion.parse(controllerVersion)!! to it
                    history += UpdateReleaseInfo("controller", controllerVersion, release.tagName, it.releaseNotes, release.publishedAt)
                } ?: run { signatureFailure = true }
            }
        }
        val latestApp = apps.maxByOrNull { it.first }?.second
        val latestController = controllers.maxByOrNull { it.first }?.second
        if (latestApp == null && latestController == null) {
            if (!signatureFailure) {
                val emptyCatalog = UpdateCatalog(
                    catalogVersion = 1,
                    channel = channel.wireValue,
                )
                cache?.save(channel, emptyCatalog)
                return UpdateCatalogResult.Success(emptyCatalog)
            }
            return UpdateCatalogResult.Failure(
                UpdateCheckFailure.SIGNATURE_INVALID,
            )
        }
        val catalog = UpdateCatalog(
            catalogVersion = 1,
            channel = channel.wireValue,
            app = latestApp,
            controller = latestController,
            history = history.sortedByDescending { it.publishedAt.orEmpty() }.take(HISTORY_LIMIT),
        )
        if (catalogParser.parse(jsonCatalog(catalog)) !is UpdateCatalogParseResult.Success) {
            return UpdateCatalogResult.Failure(UpdateCheckFailure.INVALID_CATALOG)
        }
        cache?.save(channel, catalog)
        return UpdateCatalogResult.Success(catalog)
    }

    private fun verifyAppRelease(release: GitHubRelease, version: String): AppUpdateInfo? {
        if (SemanticVersion.parse(version) == null) return null
        val artifactName = "HydroMonitor-$version.apk"
        val manifestName = "HydroMonitor-$version.manifest.json"
        val signatureName = "HydroMonitor-$version.manifest.sig"
        val artifact = release.asset(artifactName) ?: return null
        val manifestAsset = release.asset(manifestName) ?: return null
        val signatureAsset = release.asset(signatureName) ?: return null
        if (!isAllowedAssetUrl(artifact.browserDownloadUrl)) return null
        val manifestText = runCatching { httpClient.get(manifestAsset.browserDownloadUrl).body }.getOrNull()
            ?: return null
        val signatureText = runCatching { httpClient.get(signatureAsset.browserDownloadUrl).body.trim() }.getOrNull()
            ?: return null
        val verified = verifier.verify(manifestText, signatureText) as? ManifestVerificationResult.Valid ?: return null
        val manifest = (verified.manifest as? ParsedUpdateManifest.Android)?.value ?: return null
        if (manifest.releaseTag != release.tagName || manifest.versionName != version ||
            manifest.versionCode <= 0 || manifest.artifactName != artifactName ||
            manifest.artifactSize != artifact.size || manifest.minAndroidSdk < 1
        ) return null
        return AppUpdateInfo(
            versionName = manifest.versionName,
            versionCode = manifest.versionCode,
            releaseTag = release.tagName,
            releaseNotes = release.body.toReleaseNotes(),
            artifactUrl = artifact.browserDownloadUrl,
            artifactSha256 = manifest.sha256.lowercase(),
            manifestUrl = manifestAsset.browserDownloadUrl,
            signatureUrl = signatureAsset.browserDownloadUrl,
            artifactSize = manifest.artifactSize,
            publishedAt = release.publishedAt,
            manifestJson = manifestText,
            manifestSignature = signatureText,
        )
    }

    private fun verifyControllerRelease(release: GitHubRelease, version: String): ControllerUpdateInfo? {
        if (SemanticVersion.parse(version) == null) return null
        val artifactName = "hydro-esp32-v$version.bin"
        val manifestName = "hydro-esp32-v$version.manifest.json"
        val signatureName = "hydro-esp32-v$version.manifest.sig"
        val artifact = release.asset(artifactName) ?: return null
        val manifestAsset = release.asset(manifestName) ?: return null
        val signatureAsset = release.asset(signatureName) ?: return null
        if (!isAllowedAssetUrl(artifact.browserDownloadUrl)) return null
        val manifestText = runCatching { httpClient.get(manifestAsset.browserDownloadUrl).body }.getOrNull()
            ?: return null
        val signatureText = runCatching { httpClient.get(signatureAsset.browserDownloadUrl).body.trim() }.getOrNull()
            ?: return null
        val verified = verifier.verify(manifestText, signatureText) as? ManifestVerificationResult.Valid ?: return null
        val manifest = (verified.manifest as? ParsedUpdateManifest.Controller)?.value ?: return null
        if (manifest.releaseTag != release.tagName || manifest.firmwareVersion != version ||
            manifest.imageSize != artifact.size || manifest.updateProtocolVersion < 1
        ) return null
        return ControllerUpdateInfo(
            model = manifest.model,
            hardwareRevision = manifest.hardwareRevision,
            firmwareVersion = manifest.firmwareVersion,
            webVersion = manifest.webVersion,
            releaseTag = release.tagName,
            releaseNotes = release.body.toReleaseNotes(),
            imageSize = manifest.imageSize,
            artifactUrl = artifact.browserDownloadUrl,
            artifactSha256 = manifest.sha256.lowercase(),
            updateProtocolVersion = manifest.updateProtocolVersion,
            manifestUrl = manifestAsset.browserDownloadUrl,
            signatureUrl = signatureAsset.browserDownloadUrl,
            publishedAt = release.publishedAt,
            manifestJson = manifestText,
            manifestSignature = signatureText,
        )
    }

    private fun GitHubRelease.asset(name: String): GitHubReleaseAsset? =
        assets.filter { it.name == name }
            .singleOrNull()
            ?.takeIf { isAllowedAssetUrl(it.browserDownloadUrl) && it.size > 0 }

    private fun jsonCatalog(catalog: UpdateCatalog): String =
        kotlinx.serialization.json.Json.encodeToString(UpdateCatalog.serializer(), catalog)

    private companion object {
        const val DEFAULT_OWNER = "Andrealisreal"
        const val DEFAULT_REPOSITORY = "Hydro_v4"
        const val APP_TAG_PREFIX = "android-v"
        const val CONTROLLER_TAG_PREFIX = "controller-v"
        const val HISTORY_LIMIT = 5

        fun isAllowedAssetUrl(value: String): Boolean = try {
            val uri = java.net.URI(value)
            uri.scheme == "https" && uri.host in ALLOWED_ASSET_HOSTS && uri.userInfo == null
        } catch (_: Exception) {
            false
        }

        val ALLOWED_ASSET_HOSTS = setOf(
            "github.com",
            "release-assets.githubusercontent.com",
            "objects.githubusercontent.com",
        )

        fun String?.toReleaseNotes(): List<String> = this.orEmpty()
            .lineSequence()
            .map { it.trim().removePrefix("-").removePrefix("*").trim() }
            .filter { it.isNotBlank() }
            .take(20)
            .toList()
    }
}

private val GitHubJson = Json {
    ignoreUnknownKeys = true
    explicitNulls = false
}