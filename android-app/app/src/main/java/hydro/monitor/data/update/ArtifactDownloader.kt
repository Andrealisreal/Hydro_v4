package hydro.monitor.data.update

import java.io.IOException
import java.io.InputStream
import java.security.MessageDigest

data class ArtifactDownloadRequest(
    val url: String,
    val expectedSize: Long,
    val expectedSha256: String,
    val artifactName: String,
)

sealed interface ArtifactDownloadResult {
    data class Success(val file: DownloadedArtifact) : ArtifactDownloadResult
    data class Failure(val reason: ArtifactDownloadFailure) : ArtifactDownloadResult
}

enum class ArtifactDownloadFailure {
    INVALID_URL,
    NETWORK,
    SIZE_MISMATCH,
    HASH_MISMATCH,
    STORAGE,
}

data class DownloadedArtifact(val fileName: String, val byteCount: Long, val sha256: String)

data class ArtifactDownloadProgress(val receivedBytes: Long, val expectedBytes: Long)

interface ArtifactHttpClient {
    fun open(url: String): ArtifactResponse
}

interface ArtifactResponse : AutoCloseable {
    val contentLength: Long?
    val input: InputStream
}

interface ArtifactFileStore {
    /** Opens a new temporary file. Existing `.part` content must be truncated. */
    fun openPart(name: String): java.io.OutputStream

    /** Atomically replaces the final artifact with the completed part. */
    fun commitPart(name: String): Boolean

    /** Removes an incomplete part after any failure. */
    fun deletePart(name: String)
}

/** Streams one artifact without keeping it in RAM and commits only verified bytes. */
class ArtifactDownloader(
    private val httpClient: ArtifactHttpClient,
    private val fileStore: ArtifactFileStore,
    private val maxArtifactBytes: Long = DEFAULT_MAX_ARTIFACT_BYTES,
) {
    fun download(
        request: ArtifactDownloadRequest,
        onProgress: (ArtifactDownloadProgress) -> Unit = {},
    ): ArtifactDownloadResult {
        if (!request.url.startsWith("https://", ignoreCase = true) ||
            request.expectedSize <= 0 || request.expectedSize > maxArtifactBytes ||
            !request.expectedSha256.matches(HEX_SHA256)
        ) {
            return ArtifactDownloadResult.Failure(ArtifactDownloadFailure.INVALID_URL)
        }
        val safeName = request.artifactName.takeIf { isSafeName(it) }
            ?: return ArtifactDownloadResult.Failure(ArtifactDownloadFailure.STORAGE)
        var committed = false
        return try {
            httpClient.open(request.url).use { response ->
                if (response.contentLength != null && response.contentLength != request.expectedSize) {
                    return ArtifactDownloadResult.Failure(ArtifactDownloadFailure.SIZE_MISMATCH)
                }
                var count = 0L
                val digest = MessageDigest.getInstance("SHA-256")
                fileStore.openPart(safeName).use { output ->
                    val buffer = ByteArray(BUFFER_SIZE)
                    while (true) {
                        val read = response.input.read(buffer)
                        if (read < 0) break
                        count += read
                        if (count > request.expectedSize || count > maxArtifactBytes) {
                            return ArtifactDownloadResult.Failure(ArtifactDownloadFailure.SIZE_MISMATCH)
                        }
                        digest.update(buffer, 0, read)
                        output.write(buffer, 0, read)
                        onProgress(ArtifactDownloadProgress(count, request.expectedSize))
                    }
                }
                if (count != request.expectedSize) {
                    return ArtifactDownloadResult.Failure(ArtifactDownloadFailure.SIZE_MISMATCH)
                }
                val hash = digest.digest().toHex()
                if (!hash.equals(request.expectedSha256, ignoreCase = true)) {
                    return ArtifactDownloadResult.Failure(ArtifactDownloadFailure.HASH_MISMATCH)
                }
                if (!fileStore.commitPart(safeName)) {
                    return ArtifactDownloadResult.Failure(ArtifactDownloadFailure.STORAGE)
                }
                committed = true
                ArtifactDownloadResult.Success(DownloadedArtifact(safeName, count, hash))
            }
        } catch (_: IOException) {
            ArtifactDownloadResult.Failure(ArtifactDownloadFailure.NETWORK)
        } catch (_: SecurityException) {
            ArtifactDownloadResult.Failure(ArtifactDownloadFailure.STORAGE)
        } finally {
            if (!committed) fileStore.deletePart(safeName)
        }
    }

    private companion object {
        const val BUFFER_SIZE = 16 * 1024
        // Production APKs may exceed 16 MiB after native and Compose resources are packaged.
        const val DEFAULT_MAX_ARTIFACT_BYTES = 32L * 1024L * 1024L
        val HEX_SHA256 = Regex("[0-9a-fA-F]{64}")

        fun isSafeName(name: String): Boolean =
            name.isNotBlank() && name.length <= 128 &&
                name != "." && name != ".." &&
                name.all { it.isLetterOrDigit() || it == '.' || it == '-' || it == '_' }

        fun ByteArray.toHex(): String = joinToString("") { "%02x".format(it) }
    }
}