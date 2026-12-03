package hydro.monitor.data.update

import java.io.ByteArrayInputStream
import java.io.ByteArrayOutputStream
import java.io.IOException
import java.io.InputStream
import java.security.MessageDigest
import kotlin.test.Test
import kotlin.test.assertEquals
import kotlin.test.assertFalse
import kotlin.test.assertIs
import kotlin.test.assertTrue

class ArtifactDownloaderTest {
    @Test
    fun `successful stream is committed and part is kept out of final result`() {
        val bytes = "hydro-image".toByteArray()
        val store = FakeStore()
        val progress = mutableListOf<ArtifactDownloadProgress>()
        val result = downloader(bytes, store).download(request(bytes), progress::add)

        val success = assertIs<ArtifactDownloadResult.Success>(result)
        assertEquals(bytes.size.toLong(), success.file.byteCount)
        assertEquals(bytes.toList(), store.committed.toList())
        assertFalse(store.deleted)
        assertEquals(bytes.size.toLong(), progress.last().receivedBytes)
        assertEquals(bytes.size.toLong(), progress.last().expectedBytes)
    }

    @Test
    fun `hash mismatch removes incomplete part`() {
        val bytes = "hydro-image".toByteArray()
        val store = FakeStore()
        val result = downloader(bytes, store).download(request(bytes, expectedHash = "0".repeat(64)))

        assertEquals(ArtifactDownloadFailure.HASH_MISMATCH, (result as ArtifactDownloadResult.Failure).reason)
        assertTrue(store.deleted)
        assertTrue(store.committed.isEmpty())
    }

    @Test
    fun `short response is rejected and cleaned`() {
        val bytes = "hydro-image".toByteArray()
        val store = FakeStore()
        val result = downloader(bytes.copyOf(bytes.size - 1), store).download(request(bytes))

        assertEquals(ArtifactDownloadFailure.SIZE_MISMATCH, (result as ArtifactDownloadResult.Failure).reason)
        assertTrue(store.deleted)
    }

    @Test
    fun `production sized artifact above sixteen mebibytes is accepted`() {
        val bytes = ByteArray(16 * 1024 * 1024 + 1) { (it % 251).toByte() }
        val store = FakeStore()
        val result = downloader(bytes, store).download(request(bytes))

        val success = assertIs<ArtifactDownloadResult.Success>(result)
        assertEquals(bytes.size.toLong(), success.file.byteCount)
        assertEquals(bytes.toList(), store.committed.toList())
        assertFalse(store.deleted)
    }

    @Test
    fun `non https and unsafe name are rejected without opening transport`() {
        val bytes = "hydro-image".toByteArray()
        val store = FakeStore()
        val client = FakeArtifactClient(bytes)
        val downloader = ArtifactDownloader(client, store)

        assertEquals(
            ArtifactDownloadFailure.INVALID_URL,
            (downloader.download(request(bytes, url = "http://github.com/file")) as ArtifactDownloadResult.Failure).reason,
        )
        assertEquals(
            ArtifactDownloadFailure.STORAGE,
            (downloader.download(request(bytes, name = "../image.bin")) as ArtifactDownloadResult.Failure).reason,
        )
        assertEquals(0, client.opens)
    }

    @Test
    fun `content length mismatch is rejected before writing`() {
        val bytes = "hydro-image".toByteArray()
        val store = FakeStore()
        val client = FakeArtifactClient(bytes, contentLength = 1L)

        val result = ArtifactDownloader(client, store).download(request(bytes))

        assertEquals(ArtifactDownloadFailure.SIZE_MISMATCH, (result as ArtifactDownloadResult.Failure).reason)
        assertTrue(store.deleted)
        assertTrue(store.committed.isEmpty())
    }

    @Test
    fun `stream larger than declared size is rejected and never committed`() {
        val expected = "hydro-image".toByteArray()
        val actual = expected + byteArrayOf(1)
        val store = FakeStore()
        val client = FakeArtifactClient(actual, contentLength = null)

        val result = ArtifactDownloader(client, store).download(request(expected))

        assertEquals(ArtifactDownloadFailure.SIZE_MISMATCH, (result as ArtifactDownloadResult.Failure).reason)
        assertTrue(store.deleted)
        assertTrue(store.committed.isEmpty())
    }

    @Test
    fun `network failure removes part`() {
        val store = FakeStore()
        val client = object : ArtifactHttpClient {
            override fun open(url: String): ArtifactResponse = throw IOException("offline")
        }

        val bytes = "hydro-image".toByteArray()
        val result = ArtifactDownloader(client, store).download(request(bytes))

        assertEquals(ArtifactDownloadFailure.NETWORK, (result as ArtifactDownloadResult.Failure).reason)
        assertTrue(store.deleted)
        assertTrue(store.committed.isEmpty())
    }

    private fun downloader(bytes: ByteArray, store: FakeStore): ArtifactDownloader =
        ArtifactDownloader(FakeArtifactClient(bytes), store)

    private fun request(
        bytes: ByteArray,
        url: String = "https://release-assets.githubusercontent.com/file",
        name: String = "hydro.bin",
        expectedHash: String = sha256(bytes),
    ) = ArtifactDownloadRequest(url, bytes.size.toLong(), expectedHash, name)

    private class FakeArtifactClient(
        private val bytes: ByteArray,
        private val contentLength: Long? = bytes.size.toLong(),
    ) : ArtifactHttpClient {
        var opens = 0
        override fun open(url: String): ArtifactResponse {
            opens++
            return object : ArtifactResponse {
                override val contentLength: Long? = this@FakeArtifactClient.contentLength
                override val input: InputStream = ByteArrayInputStream(bytes)
                override fun close() = input.close()
            }
        }
    }

    private class FakeStore : ArtifactFileStore {
        private val part = ByteArrayOutputStream()
        var committed = ByteArray(0)
        var deleted = false

        override fun openPart(name: String) = part
        override fun commitPart(name: String): Boolean {
            committed = part.toByteArray()
            return true
        }
        override fun deletePart(name: String) {
            deleted = true
        }
    }

    private companion object {
        fun sha256(bytes: ByteArray): String = MessageDigest.getInstance("SHA-256")
            .digest(bytes)
            .joinToString("") { "%02x".format(it) }
    }
}