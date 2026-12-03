package hydro.monitor.data.update

import hydro.monitor.domain.update.UpdateCatalogResult
import hydro.monitor.domain.update.UpdateChannel
import hydro.monitor.domain.update.UpdateCheckFailure
import hydro.monitor.domain.update.UpdateCatalog
import hydro.monitor.domain.update.UpdateCatalogCache
import hydro.monitor.domain.update.ControllerUpdateInfo
import java.security.KeyPairGenerator
import java.security.Signature
import java.util.Base64
import kotlin.test.Test
import kotlin.test.assertEquals
import kotlin.test.assertIs
import kotlinx.coroutines.runBlocking
import java.io.IOException

class GitHubReleaseCatalogSourceTest {
    private val keyPair = KeyPairGenerator.getInstance("EC").apply { initialize(256) }.generateKeyPair()
    private val client = FakeTextClient()

    @Test
    fun `stable excludes prerelease and chooses highest valid app release`() = runBlocking {
        val old = appRelease("0.5.3", prerelease = false)
        val beta = appRelease("0.5.5", prerelease = true)
        val stable = appRelease("0.5.4", prerelease = false)
        client.body = "[${old.json},${beta.json},${stable.json}]"
        register(old)
        register(beta)
        register(stable)

        val result = source().load(UpdateChannel.STABLE)
        val catalog = (result as UpdateCatalogResult.Success).catalog
        assertEquals("0.5.4", catalog.app?.versionName)
    }

    @Test
    fun `stable with only prereleases returns an empty verified catalog`() = runBlocking {
        val beta = appRelease("0.5.5", prerelease = true)
        client.body = "[${beta.json}]"

        val result = source().load(UpdateChannel.STABLE)
        val catalog = assertIs<UpdateCatalogResult.Success>(result).catalog

        assertEquals(UpdateChannel.STABLE.wireValue, catalog.channel)
        assertEquals(null, catalog.app)
        assertEquals(null, catalog.controller)
    }

    @Test
    fun `beta includes prerelease but draft and incomplete release are ignored`() = runBlocking {
        val beta = appRelease("0.5.5", prerelease = true)
        val draft = appRelease("0.5.6", prerelease = true, draft = true)
        val incomplete = appRelease("0.5.7", prerelease = true, complete = false)
        client.body = "[${beta.json},${draft.json},${incomplete.json}]"
        register(beta)
        register(draft)
        register(incomplete)

        val result = source().load(UpdateChannel.BETA)
        assertEquals("0.5.5", (result as UpdateCatalogResult.Success).catalog.app?.versionName)
    }

    @Test
    fun `missing production key is returned before network`() = runBlocking {
        val result = GitHubReleaseCatalogSource(
            httpClient = client,
            verifier = ManifestSignatureVerifier(PublicKeyProvider { PublicKeyLookup.NotConfigured }),
        ).load(UpdateChannel.STABLE)

        assertEquals(UpdateCheckFailure.KEY_NOT_CONFIGURED, (result as UpdateCatalogResult.Failure).reason)
    }

    @Test
    fun `beta controller release verifies model image size and protocol`() = runBlocking {
        val controller = controllerRelease("0.1.3")
        client.body = "[${controller.json}]"
        register(controller)

        val result = source().load(UpdateChannel.BETA)
        val value = (result as UpdateCatalogResult.Success).catalog.controller

        assertEquals("Piranha ESP32 v2", value?.model)
        assertEquals("v2", value?.hardwareRevision)
        assertEquals("0.1.3", value?.firmwareVersion)
        assertEquals(8L, value?.imageSize)
        assertEquals(1, value?.updateProtocolVersion)
    }

    @Test
    fun `duplicate or non github artifact is not exposed as a candidate`() = runBlocking {
        val duplicate = appRelease("0.5.8", prerelease = true, duplicateArtifact = true)
        client.body = duplicate.json
        register(duplicate)

        val duplicateResult = source().load(UpdateChannel.BETA)
        assertIs<UpdateCatalogResult.Failure>(duplicateResult)

        val invalidUrl = appRelease(
            "0.5.9",
            prerelease = true,
            artifactUrl = "https://example.invalid/firmware.apk",
        )
        client.body = invalidUrl.json
        register(invalidUrl)

        val invalidUrlResult = source().load(UpdateChannel.BETA)
        assertIs<UpdateCatalogResult.Failure>(invalidUrlResult)
        Unit
    }

    @Test
    fun `network failure returns the last verified cache`() = runBlocking {
        val cached = UpdateCatalog(
            catalogVersion = 1,
            channel = UpdateChannel.BETA.wireValue,
            controller = ControllerUpdateInfo(
                model = "Piranha ESP32 v2",
                firmwareVersion = "0.1.2",
                webVersion = "0.2.1",
            ),
        )
        val cache = FakeCache(cached)
        client.failure = IOException("offline")

        val result = GitHubReleaseCatalogSource(
            httpClient = client,
            verifier = ManifestSignatureVerifier(PublicKeyProvider { PublicKeyLookup.Available(keyPair.public) }),
            cache = cache,
        ).load(UpdateChannel.BETA)

        val success = assertIs<UpdateCatalogResult.Success>(result)
        assertEquals(true, success.fromCache)
        assertEquals("0.1.2", success.catalog.controller?.firmwareVersion)
    }

    private fun source() = GitHubReleaseCatalogSource(
        httpClient = client,
        verifier = ManifestSignatureVerifier(PublicKeyProvider { PublicKeyLookup.Available(keyPair.public) }),
    )

    private fun register(release: ReleaseFixture) {
        client.responses[release.manifestUrl] = TextHttpResponse(200, release.manifest)
        client.responses[release.signatureUrl] = TextHttpResponse(200, release.signature)
    }

    private fun appRelease(
        version: String,
        prerelease: Boolean,
        draft: Boolean = false,
        complete: Boolean = true,
        artifactUrl: String = "https://release-assets.githubusercontent.com/$version.apk",
        duplicateArtifact: Boolean = false,
    ): ReleaseFixture {
        val tag = "android-v$version"
        val artifactName = "HydroMonitor-$version.apk"
        val manifestUrl = "https://release-assets.githubusercontent.com/$version.json"
        val signatureUrl = "https://release-assets.githubusercontent.com/$version.sig"
        val manifest = CanonicalManifestJson.encodeToString(
            AndroidUpdateManifest.serializer(),
            AndroidUpdateManifest(1, "hydro-android", version, 2, artifactName, 4, "a".repeat(64), tag, 33),
        )
        val assets = buildString {
            val artifact = "{\"name\":\"$artifactName\",\"browser_download_url\":\"$artifactUrl\",\"size\":4}"
            append(artifact)
            if (duplicateArtifact) append(", $artifact")
            if (complete) {
                append(", {\"name\":\"HydroMonitor-$version.manifest.json\",\"browser_download_url\":\"$manifestUrl\",\"size\":${manifest.length}}")
                append(", {\"name\":\"HydroMonitor-$version.manifest.sig\",\"browser_download_url\":\"$signatureUrl\",\"size\":10}")
            }
        }
        return ReleaseFixture(
            "{\"tag_name\":\"$tag\",\"draft\":$draft,\"prerelease\":$prerelease,\"assets\":[$assets]}",
            manifest,
            sign(manifest),
            manifestUrl,
            signatureUrl,
        )
    }

    private fun controllerRelease(version: String): ReleaseFixture {
        val tag = "controller-v$version"
        val artifactName = "hydro-esp32-v$version.bin"
        val artifactUrl = "https://release-assets.githubusercontent.com/$version.bin"
        val manifestUrl = "https://release-assets.githubusercontent.com/$version.json"
        val signatureUrl = "https://release-assets.githubusercontent.com/$version.sig"
        val manifest = CanonicalManifestJson.encodeToString(
            ControllerUpdateManifest.serializer(),
            ControllerUpdateManifest(
                manifestVersion = 1,
                product = "hydro-controller",
                model = "Piranha ESP32 v2",
                hardwareRevision = "v2",
                firmwareVersion = version,
                webVersion = "0.2.2",
                imageSize = 8,
                sha256 = "b".repeat(64),
                updateProtocolVersion = 1,
                releaseTag = tag,
            ),
        )
        val json = """
            {"tag_name":"$tag","draft":false,"prerelease":true,"assets":[
              {"name":"$artifactName","browser_download_url":"$artifactUrl","size":8},
              {"name":"hydro-esp32-v$version.manifest.json","browser_download_url":"$manifestUrl","size":${manifest.length}},
              {"name":"hydro-esp32-v$version.manifest.sig","browser_download_url":"$signatureUrl","size":10}
            ]}
        """.trimIndent().replace("\n", "")
        return ReleaseFixture(json, manifest, sign(manifest), manifestUrl, signatureUrl)
    }

    private fun sign(payload: String): String = Signature.getInstance("SHA256withECDSA").run {
        initSign(keyPair.private)
        update(payload.toByteArray(Charsets.UTF_8))
        Base64.getEncoder().encodeToString(sign())
    }

    private data class ReleaseFixture(
        val json: String,
        val manifest: String,
        val signature: String,
        val manifestUrl: String,
        val signatureUrl: String,
    )

    private class FakeTextClient : TextHttpClient {
        var body = "[]"
        var failure: IOException? = null
        val responses = mutableMapOf<String, TextHttpResponse>()
        override fun get(url: String): TextHttpResponse {
            failure?.let { throw it }
            return responses[url] ?: TextHttpResponse(200, body)
        }
    }

    private class FakeCache(private val catalog: UpdateCatalog) : UpdateCatalogCache {
        override fun load(channel: UpdateChannel): UpdateCatalog = catalog

        override fun save(channel: UpdateChannel, catalog: UpdateCatalog): Boolean = true
    }
}