package hydro.monitor.data.update

import java.security.KeyPairGenerator
import java.security.Signature
import java.util.Base64
import kotlin.test.Test
import kotlin.test.assertEquals
import kotlin.test.assertIs
import kotlin.test.assertTrue

class SignedManifestTest {
    private val keyPair = KeyPairGenerator.getInstance("EC").apply {
        initialize(256)
    }.generateKeyPair()
    private val verifier = ManifestSignatureVerifier(PublicKeyProvider { PublicKeyLookup.Available(keyPair.public) })

    @Test
    fun `valid android manifest and signature are accepted`() {
        val json = androidManifest()
        val result = verifier.verify(json, sign(json))

        val valid = assertIs<ManifestVerificationResult.Valid>(result)
        assertIs<ParsedUpdateManifest.Android>(valid.manifest)
        assertEquals("0.5.3", (valid.manifest as ParsedUpdateManifest.Android).value.versionName)
    }

    @Test
    fun `changed manifest is rejected`() {
        val result = verifier.verify(androidManifest().replace("0.5.3", "0.5.4"), sign(androidManifest()))

        assertEquals(
            ManifestVerificationFailure.INVALID_SIGNATURE,
            (result as ManifestVerificationResult.Invalid).reason,
        )
    }

    @Test
    fun `invalid signature encoding is rejected`() {
        val result = verifier.verify(androidManifest(), "not-base64")

        assertEquals(
            ManifestVerificationFailure.INVALID_SIGNATURE_ENCODING,
            (result as ManifestVerificationResult.Invalid).reason,
        )
    }

    @Test
    fun `missing production key is an explicit refusal`() {
        val noKeyVerifier = ManifestSignatureVerifier(PublicKeyProvider { PublicKeyLookup.NotConfigured })

        assertEquals(
            ManifestVerificationFailure.KEY_NOT_CONFIGURED,
            (noKeyVerifier.verify(androidManifest(), sign(androidManifest())) as ManifestVerificationResult.Invalid).reason,
        )
    }

    @Test
    fun `base64 public key provider accepts generated ec key and rejects malformed input`() {
        val encoded = Base64.getEncoder().encodeToString(keyPair.public.encoded)

        assertIs<PublicKeyLookup.Available>(Base64EcPublicKeyProvider(encoded).lookup())
        assertEquals(
            PublicKeyLookup.Invalid,
            Base64EcPublicKeyProvider("not-a-der-key").lookup(),
        )
        assertEquals(
            PublicKeyLookup.NotConfigured,
            Base64EcPublicKeyProvider(" ").lookup(),
        )
    }

    @Test
    fun `invalid hash and unknown product are rejected before signature`() {
        val invalidHash = androidManifest().replace("aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa", "bad")
        val unknown = androidManifest().replace("hydro-android", "other-product")

        assertEquals(ManifestVerificationFailure.INVALID_JSON, (verifier.verify(invalidHash, sign(invalidHash)) as ManifestVerificationResult.Invalid).reason)
        assertEquals(ManifestVerificationFailure.INVALID_JSON, (verifier.verify(unknown, sign(unknown)) as ManifestVerificationResult.Invalid).reason)
    }

    private fun sign(payload: String): String = Signature.getInstance("SHA256withECDSA").run {
        initSign(keyPair.private)
        update(payload.toByteArray(Charsets.UTF_8))
        Base64.getEncoder().encodeToString(sign())
    }

    private fun androidManifest(): String =
        CanonicalManifestJson.encodeToString(
            AndroidUpdateManifest.serializer(),
            AndroidUpdateManifest(
                manifestVersion = 1,
                product = "hydro-android",
                versionName = "0.5.3",
                versionCode = 2,
                artifactName = "HydroMonitor-0.5.3.apk",
                artifactSize = 4,
                sha256 = "a".repeat(64),
                releaseTag = "android-v0.5.3",
                minAndroidSdk = 33,
            ),
        )
}