package hydro.monitor.domain.update

import kotlinx.serialization.SerialName
import kotlinx.serialization.Serializable

/** Current catalog schema supported by the Android update domain. */
const val SUPPORTED_UPDATE_CATALOG_VERSION = 1

@Serializable
data class UpdateCatalog(
    @SerialName("catalog_version") val catalogVersion: Int,
    @SerialName("generated_at") val generatedAt: String? = null,
    @SerialName("channel") val channel: String = "stable",
    @SerialName("app") val app: AppUpdateInfo? = null,
    @SerialName("controller") val controller: ControllerUpdateInfo? = null,
    @SerialName("history") val history: List<UpdateReleaseInfo> = emptyList(),
)

@Serializable
data class UpdateReleaseInfo(
    @SerialName("product") val product: String,
    @SerialName("version") val version: String,
    @SerialName("release_tag") val releaseTag: String,
    @SerialName("release_notes") val releaseNotes: List<String> = emptyList(),
    @SerialName("published_at") val publishedAt: String? = null,
)

@Serializable
data class AppUpdateInfo(
    @SerialName("version_name") val versionName: String,
    @SerialName("version_code") val versionCode: Int,
    @SerialName("release_tag") val releaseTag: String? = null,
    @SerialName("mandatory") val mandatory: Boolean = false,
    @SerialName("release_notes") val releaseNotes: List<String> = emptyList(),
    @SerialName("artifact_url") val artifactUrl: String? = null,
    @SerialName("artifact_sha256") val artifactSha256: String? = null,
    @SerialName("manifest_url") val manifestUrl: String? = null,
    @SerialName("signature_url") val signatureUrl: String? = null,
    @SerialName("artifact_size") val artifactSize: Long? = null,
    @SerialName("published_at") val publishedAt: String? = null,
    @SerialName("manifest_json") val manifestJson: String? = null,
    @SerialName("manifest_signature") val manifestSignature: String? = null,
)

@Serializable
data class ControllerUpdateInfo(
    @SerialName("model") val model: String,
    @SerialName("hardware_revision") val hardwareRevision: String? = null,
    @SerialName("firmware_version") val firmwareVersion: String,
    @SerialName("web_version") val webVersion: String,
    @SerialName("release_tag") val releaseTag: String? = null,
    @SerialName("mandatory") val mandatory: Boolean = false,
    @SerialName("release_notes") val releaseNotes: List<String> = emptyList(),
    @SerialName("image_size") val imageSize: Long? = null,
    @SerialName("artifact_url") val artifactUrl: String? = null,
    @SerialName("artifact_sha256") val artifactSha256: String? = null,
    @SerialName("update_protocol_version") val updateProtocolVersion: Int? = null,
    @SerialName("manifest_url") val manifestUrl: String? = null,
    @SerialName("signature_url") val signatureUrl: String? = null,
    @SerialName("published_at") val publishedAt: String? = null,
    @SerialName("manifest_json") val manifestJson: String? = null,
    @SerialName("manifest_signature") val manifestSignature: String? = null,
)

/** Controller capabilities returned by the local update endpoint. */
@Serializable
data class ControllerInfo(
    @SerialName("model") val model: String,
    @SerialName("hardware_revision") val hardwareRevision: String,
    @SerialName("device_id") val deviceId: String? = null,
    @SerialName("firmware_version") val firmwareVersion: String,
    @SerialName("web_version") val webVersion: String,
    @SerialName("update_protocol_version") val updateProtocolVersion: Int,
    @SerialName("rollback_supported") val rollbackSupported: Boolean = false,
    @SerialName("image_upload_method") val imageUploadMethod: String = "PUT",
)

/** State of the catalog source, independent from individual product states. */
enum class UpdateCheckStatus {
    NOT_CHECKED,
    CHECKING,
    READY,
    ERROR,
}

enum class UpdateCheckFailure {
    NETWORK,
    INVALID_CATALOG,
    UNSUPPORTED_CATALOG,
    SIGNATURE_INVALID,
    KEY_NOT_CONFIGURED,
}

data class UpdateState(
    val checkStatus: UpdateCheckStatus = UpdateCheckStatus.NOT_CHECKED,
    val channel: UpdateChannel = UpdateChannel.STABLE,
    val catalog: UpdateCatalog? = null,
    val failure: UpdateCheckFailure? = null,
    val lastCheckedAtMs: Long? = null,
    val appArtifactState: UpdateArtifactState = UpdateArtifactState.NOT_STARTED,
    val controllerArtifactState: UpdateArtifactState = UpdateArtifactState.NOT_STARTED,
    val appProgressPercent: Int = 0,
    val controllerProgressPercent: Int = 0,
    val controllerIp: String? = null,
    val controllerInfo: ControllerInfo? = null,
    val controllerInfoLoading: Boolean = false,
    val controllerFailure: ControllerUpdateFailure? = null,
    val appArtifactName: String? = null,
)

/** Clears a stale controller transfer result after a fresh capability check. */
fun UpdateState.clearControllerTransferState(): UpdateState = copy(
    controllerArtifactState = UpdateArtifactState.NOT_STARTED,
    controllerProgressPercent = 0,
)

/** Applies a channel selection without performing network I/O. */
fun selectUpdateChannel(state: UpdateState, channel: UpdateChannel): UpdateState {
    if (state.channel == channel) return state
    return state.copy(
        channel = channel,
        checkStatus = UpdateCheckStatus.NOT_CHECKED,
        catalog = null,
        failure = null,
        lastCheckedAtMs = null,
        appArtifactState = UpdateArtifactState.NOT_STARTED,
        controllerArtifactState = UpdateArtifactState.NOT_STARTED,
        appProgressPercent = 0,
        controllerProgressPercent = 0,
        appArtifactName = null,
        controllerFailure = null,
    )
}

enum class ControllerUpdateFailure {
    INVALID_IP,
    NETWORK,
    PIN_REJECTED,
    PIN_LOCKED,
    MANIFEST_INVALID,
    KEY_NOT_CONFIGURED,
    SIGNATURE_INVALID,
    INCOMPATIBLE,
    HASH_MISMATCH,
    UPLOAD_TOO_LARGE,
    SAFE_STATE_REQUIRED,
    LOW_LEVEL_LATCHED,
    SERVICE_ACTIVE,
    SESSION_EXPIRED,
    SESSION_RECOVERY_DISCARDED,
    UPLOAD_ABORTED,
    CONTROLLER_ERROR,
    UPDATE_STATUS_INVALID,
    REBOOT_TIMEOUT,
    REBOOT_VERSION_MISMATCH,
}

enum class UpdateAvailability {
    NO_DATA,
    CURRENT,
    AVAILABLE,
    INCOMPATIBLE,
    INVALID,
    DOWNGRADE_BLOCKED,
}

/** Transfer/install state for one product; app and controller advance independently. */
enum class UpdateArtifactState {
    NOT_STARTED,
    DOWNLOADING,
    UPLOADING,
    READY,
    VERIFYING,
    INSTALLING,
    SUCCEEDED,
    FAILED,
}

/** Pure comparison rules for installed and catalog versions. */
object UpdateEvaluator {
    fun app(currentVersionCode: Int, candidate: AppUpdateInfo?): UpdateAvailability {
        if (candidate == null) return UpdateAvailability.NO_DATA
        if (currentVersionCode < 1 || candidate.versionCode < 1) return UpdateAvailability.INVALID
        if (SemanticVersion.parse(candidate.versionName) == null) return UpdateAvailability.INVALID
        return when {
            candidate.versionCode > currentVersionCode -> UpdateAvailability.AVAILABLE
            candidate.versionCode == currentVersionCode -> UpdateAvailability.CURRENT
            else -> UpdateAvailability.DOWNGRADE_BLOCKED
        }
    }

    fun controller(
        currentFirmwareVersion: String?,
        candidate: ControllerUpdateInfo?,
        currentModel: String? = null,
    ): UpdateAvailability {
        if (currentFirmwareVersion == null || candidate == null) return UpdateAvailability.NO_DATA
        if (currentModel != null && currentModel != candidate.model) return UpdateAvailability.INCOMPATIBLE

        val current = SemanticVersion.parse(currentFirmwareVersion) ?: return UpdateAvailability.INVALID
        val target = SemanticVersion.parse(candidate.firmwareVersion) ?: return UpdateAvailability.INVALID
        return when {
            target > current -> UpdateAvailability.AVAILABLE
            target == current -> UpdateAvailability.CURRENT
            else -> UpdateAvailability.DOWNGRADE_BLOCKED
        }
    }
}