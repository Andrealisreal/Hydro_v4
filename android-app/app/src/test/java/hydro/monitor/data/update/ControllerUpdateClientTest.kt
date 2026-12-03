package hydro.monitor.data.update

import hydro.monitor.domain.update.ControllerUpdateFailure
import hydro.monitor.domain.update.ControllerInfo
import hydro.monitor.domain.update.ControllerUpdateInfo
import hydro.monitor.domain.update.ControllerUpdateRecoveryPhase
import hydro.monitor.domain.update.PendingControllerUpdate
import kotlin.test.Test
import kotlin.test.assertEquals
import kotlin.test.assertIs
import java.io.File
import java.io.IOException
import kotlinx.coroutines.runBlocking

class ControllerUpdateClientTest {
    @Test
    fun `controller upload chunk size matches ESP32 limit`() {
        assertEquals(4 * 1024, CONTROLLER_UPDATE_CHUNK_SIZE)
    }

    @Test
    fun `controller info is decoded through local endpoint`() {
        val transport = FakeTransport(
            infoReply = HttpReply(
                200,
                """{"model":"Piranha ESP32 v2","hardware_revision":"v2","device_id":"hydro-01","firmware_version":"0.1.1","web_version":"0.2.0","update_protocol_version":1,"rollback_supported":false}""",
            ),
        )

        val result = client(transport).info()

        val success = assertIs<ControllerInfoResult.Success>(result)
        assertEquals(ControllerInfo("Piranha ESP32 v2", "v2", "hydro-01", "0.1.1", "0.2.0", 1, false), success.info)
        assertEquals(listOf("GET /api/update/info"), transport.calls)
    }

    @Test
    fun `invalid pin is rejected before transport`() = runBlocking {
        val transport = FakeTransport()
        val result = client(transport).update(info(), "12345", File("firmware.bin"))

        assertEquals(ControllerUpdateFailure.PIN_REJECTED, (result as ControllerUpdateResult.Failure).reason)
        assertEquals(0, transport.requests)
    }

    @Test
    fun `missing embedded manifest is rejected`() = runBlocking {
        val transport = FakeTransport()
        val result = client(transport).update(info().copy(manifestJson = null), "123456", File("firmware.bin"))

        assertEquals(ControllerUpdateFailure.MANIFEST_INVALID, (result as ControllerUpdateResult.Failure).reason)
    }

    @Test
    fun `successful flow opens session uploads artifact and commits`() = runBlocking {
        val transport = FakeTransport()
        val progress = mutableListOf<ControllerUpdateProgress>()
        val result = client(transport).update(
            info = info(),
            pin = "123456",
            artifact = File("firmware.bin"),
            uploadMethod = "POST",
            onProgress = { progress += it },
        )

        assertIs<ControllerUpdateResult.Success>(result)
        assertEquals(
            listOf(
                "POST /api/update/session",
                "POST /api/update/image",
                "GET /api/update/status?session_id=session-1",
                "POST /api/update/commit?session_id=session-1",
            ),
            transport.calls,
        )
        assertEquals(1, progress.size)
        assertEquals(100L, progress.single().receivedBytes)
    }

    @Test
    fun `session id is encoded in status and commit paths`() = runBlocking {
        val transport = FakeTransport(sessionReply = HttpReply(200, "{\"session_id\":\"session/1\"}"))
        val result = client(transport).update(info(), "123456", File("firmware.bin"))

        assertIs<ControllerUpdateResult.Success>(result)
        assertEquals(
            listOf(
                "POST /api/update/session",
                "PUT /api/update/image",
                "GET /api/update/status?session_id=session%2F1",
                "POST /api/update/commit?session_id=session%2F1",
            ),
            transport.calls,
        )
    }

    @Test
    fun `controller pin lock response is mapped`() = runBlocking {
        val transport = FakeTransport(sessionReply = HttpReply(400, "PinLocked"))
        val result = client(transport).update(info(), "123456", File("firmware.bin"))

        assertEquals(ControllerUpdateFailure.PIN_LOCKED, (result as ControllerUpdateResult.Failure).reason)
    }

    @Test
    fun `status with more received bytes than expected is rejected`() {
        val transport = FakeTransport(
            statusReply = HttpReply(200, "{\"state\":2,\"received_bytes\":101,\"expected_bytes\":100}"),
        )

        val result = client(transport).status("session-1")

        assertEquals(
            ControllerUpdateFailure.UPDATE_STATUS_INVALID,
            (result as ControllerUpdateStatusResult.Failure).reason,
        )
    }

    @Test
    fun `numeric controller status is mapped`() = runBlocking {
        val transport = FakeTransport(sessionReply = HttpReply(400, "{\"open_status\":6}"))
        val result = client(transport).update(info(), "123456", File("firmware.bin"))

        assertEquals(ControllerUpdateFailure.KEY_NOT_CONFIGURED, (result as ControllerUpdateResult.Failure).reason)
    }

    @Test
    fun `low level latch commit status is mapped to actionable failure`() = runBlocking {
        val transport = FakeTransport(commitReply = HttpReply(409, "{\"commit_status\":5}"))
        val result = client(transport).update(info(), "123456", File("firmware.bin"))

        assertEquals(ControllerUpdateFailure.LOW_LEVEL_LATCHED, (result as ControllerUpdateResult.Failure).reason)
    }

    @Test
    fun `running load commit status is mapped to safe state failure`() = runBlocking {
        val transport = FakeTransport(commitReply = HttpReply(409, "{\"commit_status\":7}"))
        val result = client(transport).update(info(), "123456", File("firmware.bin"))

        assertEquals(ControllerUpdateFailure.SAFE_STATE_REQUIRED, (result as ControllerUpdateResult.Failure).reason)
    }

    @Test
    fun `transport abort status is mapped`() = runBlocking {
        val transport = FakeTransport(
            uploadReply = HttpReply(400, "{\"write_status\":7}"),
            cancelReply = HttpReply(404, "{\"accepted\":false}"),
        )
        var closedSession: String? = null
        val result = client(transport).update(
            info = info(),
            pin = "123456",
            artifact = File("firmware.bin"),
            onSessionClosed = { closedSession = it },
        )

        assertEquals(ControllerUpdateFailure.UPLOAD_ABORTED, (result as ControllerUpdateResult.Failure).reason)
        assertEquals("session-1", closedSession)
        assertEquals("POST /api/update/cancel?session_id=session-1", transport.calls.last())
    }

    @Test
    fun `oversized upload status is mapped`() = runBlocking {
        val transport = FakeTransport(uploadReply = HttpReply(400, "{\"write_status\":4}"))
        val result = client(transport).update(info(), "123456", File("firmware.bin"))

        assertEquals(ControllerUpdateFailure.UPLOAD_TOO_LARGE, (result as ControllerUpdateResult.Failure).reason)
    }

    @Test
    fun `upload network failure cancels opened session`() = runBlocking {
        val transport = FakeTransport(uploadException = IOException("connection closed"))
        var closedSession: String? = null

        val result = client(transport).update(
            info = info(),
            pin = "123456",
            artifact = File("firmware.bin"),
            onSessionClosed = { closedSession = it },
        )

        assertEquals(ControllerUpdateFailure.NETWORK, (result as ControllerUpdateResult.Failure).reason)
        assertEquals("session-1", closedSession)
        assertEquals("POST /api/update/cancel?session_id=session-1", transport.calls.last())
    }

    @Test
    fun `open session recovery cancels old session instead of guessing upload offset`() {
        val transport = FakeTransport(
            infoReply = HttpReply(
                200,
                """{"model":"Piranha ESP32 v2","hardware_revision":"v2","device_id":"hydro-01","firmware_version":"0.1.1","web_version":"0.2.0","update_protocol_version":1,"rollback_supported":false}""",
            ),
            statusReply = HttpReply(200, "{\"state\":1,\"received_bytes\":42,\"expected_bytes\":100}"),
        )

        val result = client(transport).recover(openCheckpoint(), nowEpochMs = 1_000L)

        val discarded = assertIs<ControllerUpdateRecoveryResult.SessionDiscarded>(result)
        assertEquals("0.1.1", discarded.info?.firmwareVersion)
        assertEquals(
            listOf(
                "GET /api/update/status?session_id=session-1",
                "GET /api/update/info",
                "POST /api/update/cancel?session_id=session-1",
            ),
            transport.calls,
        )
    }

    @Test
    fun `waiting reboot recovery requires both target versions`() {
        val transport = FakeTransport(
            infoReply = HttpReply(
                200,
                """{"model":"Piranha ESP32 v2","hardware_revision":"v2","device_id":"hydro-01","firmware_version":"0.1.2","web_version":"0.2.1","update_protocol_version":1,"rollback_supported":false}""",
            ),
        )

        val result = client(transport).recover(
            waitingCheckpoint(),
            nowEpochMs = 1_000L,
            attempts = 1,
        )

        val confirmed = assertIs<ControllerUpdateRecoveryResult.RebootConfirmed>(result)
        assertEquals("0.1.2", confirmed.info.firmwareVersion)
        assertEquals(listOf("GET /api/update/info"), transport.calls)
    }

    @Test
    fun `waiting reboot recovery rejects a version mismatch`() {
        val transport = FakeTransport(
            infoReply = HttpReply(
                200,
                """{"model":"Piranha ESP32 v2","hardware_revision":"v2","device_id":"hydro-01","firmware_version":"0.1.2","web_version":"0.2.0","update_protocol_version":1,"rollback_supported":false}""",
            ),
        )

        val result = client(transport).recover(waitingCheckpoint(), nowEpochMs = 1_000L, attempts = 1)

        assertEquals(
            ControllerUpdateFailure.REBOOT_VERSION_MISMATCH,
            (result as ControllerUpdateRecoveryResult.Failure).reason,
        )
    }

    @Test
    fun `waiting reboot recovery polls past old version until target is visible`() {
        val transport = FakeTransport(
            infoReplies = listOf(
                HttpReply(
                    200,
                    """{"model":"Piranha ESP32 v2","hardware_revision":"v2","device_id":"hydro-01","firmware_version":"0.1.1","web_version":"0.2.0","update_protocol_version":1,"rollback_supported":false}""",
                ),
                HttpReply(
                    200,
                    """{"model":"Piranha ESP32 v2","hardware_revision":"v2","device_id":"hydro-01","firmware_version":"0.1.2","web_version":"0.2.1","update_protocol_version":1,"rollback_supported":false}""",
                ),
            ),
        )

        val result = client(transport).recover(waitingCheckpoint(), nowEpochMs = 1_000L, attempts = 2, delayMs = 0)

        assertIs<ControllerUpdateRecoveryResult.RebootConfirmed>(result)
        assertEquals(listOf("GET /api/update/info", "GET /api/update/info"), transport.calls)
    }

    @Test
    fun `expired recovery is rejected without contacting controller`() {
        val transport = FakeTransport()

        val result = client(transport).recover(waitingCheckpoint(), nowEpochMs = 5_000L, attempts = 1)

        assertEquals(ControllerUpdateFailure.SESSION_EXPIRED, (result as ControllerUpdateRecoveryResult.Failure).reason)
        assertEquals(emptyList(), transport.calls)
    }

    @Test
    fun `open session recovery preserves checkpoint when info request loses network`() {
        val transport = FakeTransport(
            infoReply = HttpReply(500, "offline"),
            statusReply = HttpReply(200, "{\"state\":1,\"received_bytes\":42,\"expected_bytes\":100}"),
        )

        val result = client(transport).recover(openCheckpoint(), nowEpochMs = 1_000L)

        assertEquals(ControllerUpdateFailure.NETWORK, (result as ControllerUpdateRecoveryResult.Failure).reason)
        assertEquals(
            listOf(
                "GET /api/update/status?session_id=session-1",
                "GET /api/update/info",
            ),
            transport.calls,
        )
    }

    @Test
    fun `waiting reboot recovery reports timeout when controller stays unavailable`() {
        val transport = FakeTransport(infoReply = HttpReply(500, "offline"))

        val result = client(transport).recover(waitingCheckpoint(), nowEpochMs = 1_000L, attempts = 1)

        assertEquals(ControllerUpdateFailure.REBOOT_TIMEOUT, (result as ControllerUpdateRecoveryResult.Failure).reason)
    }

    private fun client(transport: FakeTransport) = ControllerUpdateClient(transport)

    private fun info() = ControllerUpdateInfo(
        model = "Piranha ESP32 v2",
        firmwareVersion = "0.1.2",
        webVersion = "0.2.1",
        imageSize = 100,
        artifactUrl = "https://release-assets.githubusercontent.com/firmware.bin",
        artifactSha256 = "a".repeat(64),
        manifestJson = "{manifest}",
        manifestSignature = "signature",
    )

    private fun openCheckpoint() = PendingControllerUpdate(
        phase = ControllerUpdateRecoveryPhase.SESSION_OPEN,
        host = "192.168.31.180",
        sessionId = "session-1",
        targetFirmwareVersion = "0.1.2",
        targetWebVersion = "0.2.1",
        artifactName = "firmware.bin",
        artifactSha256 = "a".repeat(64),
        artifactSize = 100,
        expiresAtEpochMs = 2_000L,
    )

    private fun waitingCheckpoint() = openCheckpoint().waitingForReboot(2_000L)

    private class FakeTransport(
        private val sessionReply: HttpReply = HttpReply(200, "{\"session_id\":\"session-1\"}"),
        private val infoReply: HttpReply = HttpReply(500, "offline"),
        private val statusReply: HttpReply = HttpReply(200, "{\"state\":2,\"received_bytes\":100,\"expected_bytes\":100}"),
        private val infoReplies: List<HttpReply> = listOf(infoReply),
        private val uploadReply: HttpReply = HttpReply(200, "{\"accepted\":true}"),
        private val uploadException: IOException? = null,
        private val commitReply: HttpReply = HttpReply(200, "{\"accepted\":true}"),
        private val cancelReply: HttpReply = HttpReply(200, "{\"accepted\":true}"),
    ) : ControllerUpdateTransport {
        var requests = 0
        val calls = mutableListOf<String>()
        private var infoReplyIndex = 0

        override fun request(method: String, path: String, body: ByteArray?, contentType: String?): HttpReply {
            requests++
            calls += "$method $path"
            return when {
                path == "/api/update/info" -> infoReplies.getOrElse(infoReplyIndex++) { infoReplies.last() }
                path.startsWith("/api/update/status") -> statusReply
                path == "/api/update/session" -> sessionReply
                path.startsWith("/api/update/commit") -> commitReply
                path.startsWith("/api/update/cancel") -> cancelReply
                else -> HttpReply(200, "{}")
            }
        }

        override fun upload(
            path: String,
            file: File,
            sessionId: String,
            onProgress: (ControllerUpdateProgress) -> Unit,
            httpMethod: String,
        ): HttpReply {
            calls += "$httpMethod $path"
            uploadException?.let { throw it }
            onProgress(ControllerUpdateProgress(100, 100))
            return uploadReply
        }
    }
}