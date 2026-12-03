package hydro.monitor.domain.update

/** Phase persisted while a local controller update is not yet confirmed. */
enum class ControllerUpdateRecoveryPhase {
    SESSION_OPEN,
    WAITING_FOR_REBOOT,
}

/**
 * Non-secret checkpoint for recovering a local controller update after an app
 * process restart. The PIN, manifest and detached signature are deliberately
 * absent: they must be entered or downloaded again rather than persisted.
 */
data class PendingControllerUpdate(
    val phase: ControllerUpdateRecoveryPhase,
    val host: String,
    val sessionId: String? = null,
    val targetFirmwareVersion: String,
    val targetWebVersion: String,
    val artifactName: String,
    val artifactSha256: String,
    val artifactSize: Long,
    val expiresAtEpochMs: Long,
) {
    /** Returns true when the local recovery record must no longer be used. */
    fun isExpired(nowEpochMs: Long): Boolean = nowEpochMs >= expiresAtEpochMs

    /** Creates the post-commit checkpoint without retaining the session token. */
    fun waitingForReboot(expiresAtEpochMs: Long): PendingControllerUpdate = copy(
        phase = ControllerUpdateRecoveryPhase.WAITING_FOR_REBOOT,
        sessionId = null,
        expiresAtEpochMs = expiresAtEpochMs,
    )
}

const val CONTROLLER_UPDATE_SESSION_RECOVERY_TTL_MS = 10L * 60L * 1000L
const val CONTROLLER_UPDATE_REBOOT_RECOVERY_TTL_MS = 2L * 60L * 1000L