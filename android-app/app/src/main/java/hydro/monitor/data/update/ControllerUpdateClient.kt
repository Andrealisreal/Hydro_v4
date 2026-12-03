package hydro.monitor.data.update

import hydro.monitor.domain.update.ControllerUpdateFailure
import hydro.monitor.domain.update.ControllerInfo
import hydro.monitor.domain.update.ControllerUpdateInfo
import hydro.monitor.domain.update.ControllerUpdateRecoveryPhase
import hydro.monitor.domain.update.PendingControllerUpdate
import kotlinx.serialization.json.Json
import java.io.File
import java.io.IOException
import java.net.HttpURLConnection
import java.net.InetAddress
import java.net.URL
import java.net.URLEncoder
import java.nio.charset.StandardCharsets

data class ControllerUpdateProgress(val receivedBytes: Long, val expectedBytes: Long)

/** Maximum multipart image chunk accepted by the ESP32 HTTP update handler. */
internal const val CONTROLLER_UPDATE_CHUNK_SIZE = 4 * 1024

data class ControllerUpdateStatus(
    val state: Int,
    val receivedBytes: Long,
    val expectedBytes: Long,
)

sealed interface ControllerUpdateRecoveryResult {
    data class SessionDiscarded(val info: ControllerInfo?) : ControllerUpdateRecoveryResult
    data class RebootConfirmed(val info: ControllerInfo) : ControllerUpdateRecoveryResult
    data class Failure(val reason: ControllerUpdateFailure) : ControllerUpdateRecoveryResult
}

sealed interface ControllerUpdateStatusResult {
    data class Success(val status: ControllerUpdateStatus) : ControllerUpdateStatusResult
    data class Failure(val reason: ControllerUpdateFailure) : ControllerUpdateStatusResult
}

sealed interface ControllerUpdateResult {
    data class Success(val rebootExpected: Boolean = false) : ControllerUpdateResult
    data class Failure(val reason: ControllerUpdateFailure) : ControllerUpdateResult
}

interface ControllerUpdateTransport {
    fun request(method: String, path: String, body: ByteArray? = null, contentType: String? = null): HttpReply
    fun upload(
        path: String,
        file: File,
        sessionId: String,
        onProgress: (ControllerUpdateProgress) -> Unit,
        httpMethod: String = "POST",
    ): HttpReply
}

data class HttpReply(val statusCode: Int, val body: String)

sealed interface ControllerInfoResult {
    data class Success(val info: ControllerInfo) : ControllerInfoResult
    data class Failure(val reason: ControllerUpdateFailure) : ControllerInfoResult
}

class UrlConnectionControllerTransport(
    private val host: String,
    private val connectTimeoutMs: Int = 5_000,
    private val readTimeoutMs: Int = 180_000,
) : ControllerUpdateTransport {
    init {
        require(isValidIp(host)) { "Controller host must be an IPv4 address" }
    }

    override fun request(method: String, path: String, body: ByteArray?, contentType: String?): HttpReply {
        val connection = open(method, path)
        try {
            if (body != null) {
                connection.doOutput = true
                connection.setRequestProperty("Content-Type", contentType ?: "text/plain; charset=utf-8")
                connection.outputStream.use { it.write(body) }
            }
            return HttpReply(connection.responseCode, connection.readBody())
        } finally {
            connection.disconnect()
        }
    }

    override fun upload(
        path: String,
        file: File,
        sessionId: String,
        onProgress: (ControllerUpdateProgress) -> Unit,
        httpMethod: String,
    ): HttpReply {
        val boundary = "HydroBoundary${System.nanoTime()}"
        val connection = open(httpMethod, "$path?session_id=${URLEncoder.encode(sessionId, StandardCharsets.UTF_8.name())}")
        try {
            connection.doOutput = true
            connection.setRequestProperty("Connection", "close")
            connection.setRequestProperty("Content-Type", "multipart/form-data; boundary=$boundary")
            val prefix = "--$boundary\r\nContent-Disposition: form-data; name=\"firmware\"; filename=\"${file.name}\"\r\nContent-Type: application/octet-stream\r\n\r\n".toByteArray()
            val suffix = "\r\n--$boundary--\r\n".toByteArray()
            val contentLength = prefix.size.toLong() + file.length() + suffix.size.toLong()
            connection.setFixedLengthStreamingMode(contentLength)
            connection.outputStream.use { output ->
                output.write(prefix)
                file.inputStream().use { input ->
                    val buffer = ByteArray(CONTROLLER_UPDATE_CHUNK_SIZE)
                    var sent = 0L
                    while (true) {
                        val read = input.read(buffer)
                        if (read < 0) break
                        output.write(buffer, 0, read)
                        sent += read
                        onProgress(ControllerUpdateProgress(sent, file.length()))
                    }
                }
                output.write(suffix)
            }
            return HttpReply(connection.responseCode, connection.readBody())
        } finally {
            connection.disconnect()
        }
    }

    private fun open(method: String, path: String): HttpURLConnection {
        val connection = URL("http://$host$path").openConnection() as HttpURLConnection
        connection.requestMethod = method
        connection.connectTimeout = connectTimeoutMs
        connection.readTimeout = readTimeoutMs
        connection.setRequestProperty("Accept", "application/json")
        connection.setRequestProperty("User-Agent", "HydroMonitor-Android")
        return connection
    }

    private companion object {
        fun isValidIp(value: String): Boolean = runCatching { InetAddress.getByName(value).hostAddress == value }.getOrDefault(false)
    }
}

class ControllerUpdateClient(private val transport: ControllerUpdateTransport) {
    fun info(): ControllerInfoResult {
        return try {
            val reply = transport.request("GET", "/api/update/info")
            if (reply.statusCode !in 200..299) {
                ControllerInfoResult.Failure(mapFailure(reply.body, reply.statusCode))
            } else {
                val value = ControllerJson.decodeFromString<ControllerInfo>(reply.body)
                ControllerInfoResult.Success(value)
            }
        } catch (_: kotlinx.serialization.SerializationException) {
            ControllerInfoResult.Failure(ControllerUpdateFailure.CONTROLLER_ERROR)
        } catch (_: IOException) {
            ControllerInfoResult.Failure(ControllerUpdateFailure.NETWORK)
        }
    }

    fun waitForInfo(
        attempts: Int = DEFAULT_RECONNECT_ATTEMPTS,
        delayMs: Long = DEFAULT_RECONNECT_DELAY_MS,
    ): ControllerInfoResult {
        require(attempts > 0) { "attempts must be positive" }
        repeat(attempts - 1) {
            when (val result = info()) {
                is ControllerInfoResult.Success -> return result
                is ControllerInfoResult.Failure -> if (result.reason != ControllerUpdateFailure.NETWORK) return result
            }
            Thread.sleep(delayMs)
        }
        return info()
    }

    fun recover(
        checkpoint: PendingControllerUpdate,
        nowEpochMs: Long,
        attempts: Int = DEFAULT_RECONNECT_ATTEMPTS,
        delayMs: Long = DEFAULT_RECONNECT_DELAY_MS,
    ): ControllerUpdateRecoveryResult {
        if (checkpoint.isExpired(nowEpochMs)) {
            return ControllerUpdateRecoveryResult.Failure(ControllerUpdateFailure.SESSION_EXPIRED)
        }
        return when (checkpoint.phase) {
            ControllerUpdateRecoveryPhase.SESSION_OPEN -> recoverOpenSession(checkpoint)
            ControllerUpdateRecoveryPhase.WAITING_FOR_REBOOT -> recoverReboot(checkpoint, attempts, delayMs)
        }
    }

    fun status(sessionId: String): ControllerUpdateStatusResult {
        if (sessionId.isBlank()) return ControllerUpdateStatusResult.Failure(ControllerUpdateFailure.UPDATE_STATUS_INVALID)
        return try {
            val reply = transport.request(
                "GET",
                "/api/update/status?session_id=${java.net.URLEncoder.encode(sessionId, StandardCharsets.UTF_8.name())}",
            )
            if (reply.statusCode !in 200..299) {
                ControllerUpdateStatusResult.Failure(mapFailure(reply.body, reply.statusCode))
            } else {
                val value = ControllerJson.decodeFromString<ControllerUpdateStatusPayload>(reply.body)
                if (value.state < 0 || value.receivedBytes < 0 || value.expectedBytes < 0 ||
                    value.receivedBytes > value.expectedBytes
                ) {
                    ControllerUpdateStatusResult.Failure(ControllerUpdateFailure.UPDATE_STATUS_INVALID)
                } else {
                    ControllerUpdateStatusResult.Success(
                        ControllerUpdateStatus(value.state, value.receivedBytes, value.expectedBytes),
                    )
                }
            }
        } catch (_: kotlinx.serialization.SerializationException) {
            ControllerUpdateStatusResult.Failure(ControllerUpdateFailure.UPDATE_STATUS_INVALID)
        } catch (_: IOException) {
            ControllerUpdateStatusResult.Failure(ControllerUpdateFailure.NETWORK)
        } catch (_: IllegalArgumentException) {
            ControllerUpdateStatusResult.Failure(ControllerUpdateFailure.UPDATE_STATUS_INVALID)
        }
    }

    fun cancel(sessionId: String): Boolean {
        if (sessionId.isBlank()) return false
        return runCatching {
            val reply = transport.request(
                "POST",
                "/api/update/cancel?session_id=${java.net.URLEncoder.encode(sessionId, StandardCharsets.UTF_8.name())}",
            )
            reply.statusCode in 200..299
        }.getOrDefault(false)
    }

    suspend fun update(
        info: ControllerUpdateInfo,
        pin: String,
        artifact: File,
        uploadMethod: String = "PUT",
        onProgress: (ControllerUpdateProgress) -> Unit = {},
        onSessionOpened: suspend (String) -> Unit = {},
        onSessionClosed: suspend (String) -> Unit = {},
        onCommitted: suspend (String) -> Unit = {},
    ): ControllerUpdateResult {
        if (!pin.matches(Regex("\\d{6}"))) return ControllerUpdateResult.Failure(ControllerUpdateFailure.PIN_REJECTED)
        val manifest = info.manifestJson ?: return ControllerUpdateResult.Failure(ControllerUpdateFailure.MANIFEST_INVALID)
        val signature = info.manifestSignature ?: return ControllerUpdateResult.Failure(ControllerUpdateFailure.SIGNATURE_INVALID)
        var openedSessionId: String? = null
        return try {
            val sessionBody = "pin=${pin}\nmanifest=${manifest}\nsignature=${signature}\n"
            val session = transport.request("POST", "/api/update/session", sessionBody.toByteArray(), "text/plain; charset=utf-8")
            if (session.statusCode !in 200..299) return ControllerUpdateResult.Failure(mapFailure(session.body, session.statusCode))
            val sessionId = Regex("\"session_id\"\\s*:\\s*\"([^\"]+)\"").find(session.body)?.groupValues?.get(1)
                ?: return ControllerUpdateResult.Failure(ControllerUpdateFailure.CONTROLLER_ERROR)
            openedSessionId = sessionId
            onSessionOpened(sessionId)
            val upload = transport.upload("/api/update/image", artifact, sessionId, onProgress, uploadMethod)
            if (upload.statusCode !in 200..299) {
                val reason = mapFailure(upload.body, upload.statusCode)
                if (cancel(sessionId) ||
                    reason == ControllerUpdateFailure.UPLOAD_ABORTED ||
                    reason == ControllerUpdateFailure.UPLOAD_TOO_LARGE
                ) {
                    onSessionClosed(sessionId)
                }
                return ControllerUpdateResult.Failure(reason)
            }
            when (val status = status(sessionId)) {
                is ControllerUpdateStatusResult.Failure -> {
                    if (cancel(sessionId)) onSessionClosed(sessionId)
                    return ControllerUpdateResult.Failure(status.reason)
                }
                is ControllerUpdateStatusResult.Success -> if (status.status.state != READY_STATE) {
                    if (cancel(sessionId)) onSessionClosed(sessionId)
                    return ControllerUpdateResult.Failure(ControllerUpdateFailure.UPDATE_STATUS_INVALID)
                }
            }
            val encodedSessionId = URLEncoder.encode(sessionId, StandardCharsets.UTF_8.name())
            val commit = transport.request("POST", "/api/update/commit?session_id=$encodedSessionId")
            if (commit.statusCode !in 200..299) {
                if (cancel(sessionId)) onSessionClosed(sessionId)
                return ControllerUpdateResult.Failure(mapFailure(commit.body, commit.statusCode))
            }
            onCommitted(sessionId)
            ControllerUpdateResult.Success(rebootExpected = true)
        } catch (_: IOException) {
            openedSessionId?.let { sessionId ->
                if (cancel(sessionId)) onSessionClosed(sessionId)
            }
            ControllerUpdateResult.Failure(ControllerUpdateFailure.NETWORK)
        } catch (_: IllegalArgumentException) {
            openedSessionId?.let { sessionId ->
                if (cancel(sessionId)) onSessionClosed(sessionId)
            }
            ControllerUpdateResult.Failure(ControllerUpdateFailure.INVALID_IP)
        }
    }

    private fun mapFailure(body: String, statusCode: Int): ControllerUpdateFailure {
        if (body.contains("PinLocked", ignoreCase = true)) return ControllerUpdateFailure.PIN_LOCKED
        if (body.contains("Signature", ignoreCase = true)) return ControllerUpdateFailure.SIGNATURE_INVALID
        if (body.contains("Manifest", ignoreCase = true)) return ControllerUpdateFailure.MANIFEST_INVALID
        if (body.contains("Service", ignoreCase = true)) return ControllerUpdateFailure.SERVICE_ACTIVE
        if (body.contains("Safe", ignoreCase = true)) return ControllerUpdateFailure.SAFE_STATE_REQUIRED
        val openStatus = Regex("\"open_status\"\\s*:\\s*(\\d+)").find(body)?.groupValues?.get(1)?.toIntOrNull()
        when (openStatus) {
            6 -> return ControllerUpdateFailure.KEY_NOT_CONFIGURED
            7 -> return ControllerUpdateFailure.SIGNATURE_INVALID
            8 -> return ControllerUpdateFailure.INCOMPATIBLE
        }
        val writeStatus = Regex("\"write_status\"\\s*:\\s*(\\d+)").find(body)?.groupValues?.get(1)?.toIntOrNull()
        when (writeStatus) {
            2 -> return ControllerUpdateFailure.SESSION_EXPIRED
            3 -> return ControllerUpdateFailure.CONTROLLER_ERROR
            4 -> return ControllerUpdateFailure.UPLOAD_TOO_LARGE
            5 -> return ControllerUpdateFailure.CONTROLLER_ERROR
            6 -> return ControllerUpdateFailure.HASH_MISMATCH
            7 -> return ControllerUpdateFailure.UPLOAD_ABORTED
        }
        val commitStatus = Regex("\"commit_status\"\\s*:\\s*(\\d+)").find(body)?.groupValues?.get(1)?.toIntOrNull()
        when (commitStatus) {
            5 -> return ControllerUpdateFailure.SAFE_STATE_REQUIRED
            6 -> return ControllerUpdateFailure.SERVICE_ACTIVE
            7 -> return ControllerUpdateFailure.SAFE_STATE_REQUIRED
        }
        return if (statusCode == 408 || statusCode >= 500) ControllerUpdateFailure.NETWORK
        else ControllerUpdateFailure.CONTROLLER_ERROR
    }

    private fun recoverOpenSession(checkpoint: PendingControllerUpdate): ControllerUpdateRecoveryResult {
        val sessionId = checkpoint.sessionId
            ?: return ControllerUpdateRecoveryResult.Failure(ControllerUpdateFailure.UPDATE_STATUS_INVALID)
        return when (val result = status(sessionId)) {
            is ControllerUpdateStatusResult.Failure -> {
                if (result.reason == ControllerUpdateFailure.NETWORK) {
                    ControllerUpdateRecoveryResult.Failure(ControllerUpdateFailure.NETWORK)
                } else {
                    ControllerUpdateRecoveryResult.Failure(ControllerUpdateFailure.SESSION_EXPIRED)
                }
            }
            is ControllerUpdateStatusResult.Success -> {
                // The controller has no range/chunk-resume contract. Never guess an
                // upload offset after process death; discard the old inactive slot.
                val currentInfo = when (val infoResult = info()) {
                    is ControllerInfoResult.Success -> infoResult.info
                    is ControllerInfoResult.Failure -> {
                        if (infoResult.reason == ControllerUpdateFailure.NETWORK) {
                            return ControllerUpdateRecoveryResult.Failure(ControllerUpdateFailure.NETWORK)
                        }
                        null
                    }
                }
                if (!cancel(sessionId)) {
                    return ControllerUpdateRecoveryResult.Failure(ControllerUpdateFailure.NETWORK)
                }
                ControllerUpdateRecoveryResult.SessionDiscarded(currentInfo)
            }
        }
    }

    private fun recoverReboot(
        checkpoint: PendingControllerUpdate,
        attempts: Int,
        delayMs: Long,
    ): ControllerUpdateRecoveryResult {
        require(attempts > 0) { "attempts must be positive" }
        var mismatchedInfo: ControllerInfo? = null
        repeat(attempts) { attempt ->
            when (val result = info()) {
                is ControllerInfoResult.Failure -> if (result.reason != ControllerUpdateFailure.NETWORK) {
                    return ControllerUpdateRecoveryResult.Failure(result.reason)
                }
                is ControllerInfoResult.Success -> {
                    if (result.info.firmwareVersion == checkpoint.targetFirmwareVersion &&
                        result.info.webVersion == checkpoint.targetWebVersion
                    ) {
                        return ControllerUpdateRecoveryResult.RebootConfirmed(result.info)
                    }
                    mismatchedInfo = result.info
                }
            }
            if (attempt < attempts - 1) Thread.sleep(delayMs)
        }
        return ControllerUpdateRecoveryResult.Failure(
            if (mismatchedInfo == null) ControllerUpdateFailure.REBOOT_TIMEOUT
            else ControllerUpdateFailure.REBOOT_VERSION_MISMATCH,
        )
    }

    private companion object {
        const val DEFAULT_RECONNECT_ATTEMPTS = 30
        const val DEFAULT_RECONNECT_DELAY_MS = 2_000L
        const val READY_STATE = 2
        val ControllerJson = Json { ignoreUnknownKeys = true }
    }
}

@kotlinx.serialization.Serializable
private data class ControllerUpdateStatusPayload(
    val state: Int,
    @kotlinx.serialization.SerialName("received_bytes") val receivedBytes: Long,
    @kotlinx.serialization.SerialName("expected_bytes") val expectedBytes: Long,
)

private fun HttpURLConnection.readBody(): String = (if (responseCode in 200..399) inputStream else errorStream)
    ?.bufferedReader(Charsets.UTF_8)?.use { it.readText() }.orEmpty()