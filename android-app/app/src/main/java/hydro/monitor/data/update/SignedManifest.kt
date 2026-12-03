package hydro.monitor.data.update

import hydro.monitor.domain.parser.DefaultJson
import kotlinx.serialization.SerialName
import kotlinx.serialization.Serializable
import kotlinx.serialization.SerializationException
import kotlinx.serialization.json.Json
import kotlinx.serialization.json.jsonObject
import java.security.KeyFactory
import java.security.PublicKey
import java.security.Signature
import java.security.spec.X509EncodedKeySpec
import java.util.Base64

@Serializable
data class AndroidUpdateManifest(
    @SerialName("manifest_version") val manifestVersion: Int,
    val product: String,
    @SerialName("version_name") val versionName: String,
    @SerialName("version_code") val versionCode: Int,
    @SerialName("artifact_name") val artifactName: String,
    @SerialName("artifact_size") val artifactSize: Long,
    val sha256: String,
    @SerialName("release_tag") val releaseTag: String,
    @SerialName("min_android_sdk") val minAndroidSdk: Int,
)

@Serializable
data class ControllerUpdateManifest(
    @SerialName("manifest_version") val manifestVersion: Int,
    val product: String,
    val model: String,
    @SerialName("hardware_revision") val hardwareRevision: String? = null,
    @SerialName("firmware_version") val firmwareVersion: String,
    @SerialName("web_version") val webVersion: String,
    @SerialName("image_size") val imageSize: Long,
    val sha256: String,
    @SerialName("update_protocol_version") val updateProtocolVersion: Int,
    @SerialName("min_allowed_firmware_version") val minAllowedFirmwareVersion: String? = null,
    @SerialName("release_tag") val releaseTag: String,
)

sealed interface ParsedUpdateManifest {
    data class Android(val value: AndroidUpdateManifest, val canonicalJson: String) : ParsedUpdateManifest
    data class Controller(val value: ControllerUpdateManifest, val canonicalJson: String) : ParsedUpdateManifest
}

enum class ManifestVerificationFailure {
    INVALID_JSON,
    UNSUPPORTED_MANIFEST,
    INVALID_SIGNATURE_ENCODING,
    INVALID_PUBLIC_KEY,
    INVALID_SIGNATURE,
    KEY_NOT_CONFIGURED,
}

sealed interface ManifestVerificationResult {
    data class Valid(val manifest: ParsedUpdateManifest) : ManifestVerificationResult
    data class Invalid(val reason: ManifestVerificationFailure) : ManifestVerificationResult
}

/** Public-key lookup that makes an absent production key an explicit state. */
sealed interface PublicKeyLookup {
    data object NotConfigured : PublicKeyLookup
    data class Available(val key: PublicKey) : PublicKeyLookup
    data object Invalid : PublicKeyLookup
}

fun interface PublicKeyProvider {
    fun lookup(): PublicKeyLookup
}

/** Decodes DER/X9.62 Base64 public keys; no private key is accepted here. */
class Base64EcPublicKeyProvider(private val encodedKey: String?) : PublicKeyProvider {
    override fun lookup(): PublicKeyLookup {
        if (encodedKey.isNullOrBlank()) return PublicKeyLookup.NotConfigured
        return try {
            val der = Base64.getDecoder().decode(encodedKey.trim())
            val key = KeyFactory.getInstance("EC").generatePublic(X509EncodedKeySpec(der))
            PublicKeyLookup.Available(key)
        } catch (_: Exception) {
            PublicKeyLookup.Invalid
        }
    }
}

/**
 * Verifies the canonical manifest bytes before a catalog candidate is exposed.
 * The verifier intentionally refuses to operate without a production public key.
 */
class ManifestSignatureVerifier(
    private val publicKeyProvider: PublicKeyProvider,
    private val json: Json = CanonicalManifestJson,
) {
    fun keyConfigurationFailure(): ManifestVerificationFailure? = when (publicKeyProvider.lookup()) {
        PublicKeyLookup.NotConfigured -> ManifestVerificationFailure.KEY_NOT_CONFIGURED
        PublicKeyLookup.Invalid -> ManifestVerificationFailure.INVALID_PUBLIC_KEY
        is PublicKeyLookup.Available -> null
    }

    fun verify(manifestJson: String, signatureBase64: String): ManifestVerificationResult {
        val parsed = parse(manifestJson) ?: return ManifestVerificationResult.Invalid(
            ManifestVerificationFailure.INVALID_JSON,
        )
        val key = when (val lookup = publicKeyProvider.lookup()) {
            PublicKeyLookup.NotConfigured -> return ManifestVerificationResult.Invalid(
                ManifestVerificationFailure.KEY_NOT_CONFIGURED,
            )
            PublicKeyLookup.Invalid -> return ManifestVerificationResult.Invalid(
                ManifestVerificationFailure.INVALID_PUBLIC_KEY,
            )
            is PublicKeyLookup.Available -> lookup.key
        }
        val signature = try {
            Base64.getDecoder().decode(signatureBase64.trim())
        } catch (_: IllegalArgumentException) {
            return ManifestVerificationResult.Invalid(ManifestVerificationFailure.INVALID_SIGNATURE_ENCODING)
        }
        val valid = try {
            Signature.getInstance("SHA256withECDSA").run {
                initVerify(key)
                update(parsed.canonicalBytes())
                verify(signature)
            }
        } catch (_: Exception) {
            false
        }
        return if (valid) ManifestVerificationResult.Valid(parsed)
        else ManifestVerificationResult.Invalid(ManifestVerificationFailure.INVALID_SIGNATURE)
    }

    private fun parse(payload: String): ParsedUpdateManifest? {
        return try {
            val element = json.parseToJsonElement(payload)
            val product = element.jsonObject["product"]?.toString()?.trim('"')
            when (product) {
                "hydro-android" -> {
                    val value = json.decodeFromJsonElement(AndroidUpdateManifest.serializer(), element)
                    if (value.manifestVersion != MANIFEST_VERSION || !isValidHash(value.sha256)) return null
                    ParsedUpdateManifest.Android(value, json.encodeToString(AndroidUpdateManifest.serializer(), value))
                }
                "hydro-controller" -> {
                    val value = json.decodeFromJsonElement(ControllerUpdateManifest.serializer(), element)
                    if (value.manifestVersion != MANIFEST_VERSION || !isValidHash(value.sha256)) return null
                    ParsedUpdateManifest.Controller(value, json.encodeToString(ControllerUpdateManifest.serializer(), value))
                }
                else -> null
            }
        } catch (_: SerializationException) {
            null
        } catch (_: IllegalArgumentException) {
            null
        }
    }

    private companion object {
        const val MANIFEST_VERSION = 1

        fun isValidHash(value: String): Boolean = value.matches(Regex("[0-9a-fA-F]{64}"))
    }
}

/** Canonical JSON configuration: declaration order, compact UTF-8, all defaults. */
val CanonicalManifestJson: Json = Json {
    ignoreUnknownKeys = false
    encodeDefaults = true
    explicitNulls = false
}

private fun ParsedUpdateManifest.canonicalBytes(): ByteArray = when (this) {
    is ParsedUpdateManifest.Android -> canonicalJson.toByteArray(Charsets.UTF_8)
    is ParsedUpdateManifest.Controller -> canonicalJson.toByteArray(Charsets.UTF_8)
}