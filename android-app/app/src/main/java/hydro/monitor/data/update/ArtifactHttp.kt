package hydro.monitor.data.update

import java.io.IOException
import java.net.HttpURLConnection
import java.net.URL

/** Streaming GitHub asset client; the caller owns the response lifetime. */
class UrlConnectionArtifactHttpClient(
    private val connectTimeoutMs: Int = 10_000,
    private val readTimeoutMs: Int = 60_000,
) : ArtifactHttpClient {
    override fun open(url: String): ArtifactResponse {
        val connection = URL(url).openConnection() as HttpURLConnection
        if (!isAllowedUrl(connection.url)) {
            connection.disconnect()
            throw IOException("Artifact URL is not allowed")
        }
        connection.requestMethod = "GET"
        connection.connectTimeout = connectTimeoutMs
        connection.readTimeout = readTimeoutMs
        connection.setRequestProperty("Accept", "application/octet-stream")
        connection.setRequestProperty("User-Agent", "HydroMonitor-Android")
        val status = connection.responseCode
        if (status !in 200..299) {
            connection.disconnect()
            throw IOException("Artifact HTTP $status")
        }
        return ConnectionArtifactResponse(connection)
    }

    private companion object {
        val ALLOWED_HOSTS = setOf(
            "github.com",
            "release-assets.githubusercontent.com",
            "objects.githubusercontent.com",
        )

        fun isAllowedUrl(url: URL): Boolean =
            url.protocol.equals("https", ignoreCase = true) && url.host in ALLOWED_HOSTS &&
                url.userInfo == null
    }
}

private class ConnectionArtifactResponse(private val connection: HttpURLConnection) : ArtifactResponse {
    override val contentLength: Long? = connection.contentLengthLong.takeIf { it >= 0L }
    override val input = connection.inputStream

    override fun close() {
        input.close()
        connection.disconnect()
    }
}