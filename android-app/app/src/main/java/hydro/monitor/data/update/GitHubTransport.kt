package hydro.monitor.data.update

import java.io.IOException
import java.net.HttpURLConnection
import java.net.URL

/** Minimal response returned by a text HTTP adapter. */
data class TextHttpResponse(val statusCode: Int, val body: String)

/** Replaceable HTTP boundary used by the GitHub source and its tests. */
interface TextHttpClient {
    fun get(url: String): TextHttpResponse
}

class GitHubHttpException(val statusCode: Int) : IOException("GitHub HTTP $statusCode")

/** JDK/Android HTTPS client with bounded response size and no credentials. */
class UrlConnectionTextHttpClient(
    private val connectTimeoutMs: Int = DEFAULT_CONNECT_TIMEOUT_MS,
    private val readTimeoutMs: Int = DEFAULT_READ_TIMEOUT_MS,
    private val maxResponseBytes: Int = DEFAULT_MAX_RESPONSE_BYTES,
) : TextHttpClient {
    override fun get(url: String): TextHttpResponse {
        val connection = URL(url).openConnection() as HttpURLConnection
        try {
            require(connection.url.protocol.equals("https", ignoreCase = true)) {
                "Only HTTPS is allowed"
            }
            connection.requestMethod = "GET"
            connection.connectTimeout = connectTimeoutMs
            connection.readTimeout = readTimeoutMs
            connection.setRequestProperty("Accept", "application/vnd.github+json")
            connection.setRequestProperty("User-Agent", "HydroMonitor-Android")
            val status = connection.responseCode
            if (status !in 200..299) throw GitHubHttpException(status)
            val bytes = connection.inputStream.use { input ->
                input.readBounded(maxResponseBytes)
            }
            return TextHttpResponse(status, bytes.toString(Charsets.UTF_8))
        } finally {
            connection.disconnect()
        }
    }

    private companion object {
        const val DEFAULT_CONNECT_TIMEOUT_MS = 10_000
        const val DEFAULT_READ_TIMEOUT_MS = 30_000
        const val DEFAULT_MAX_RESPONSE_BYTES = 2 * 1024 * 1024
    }
}

private fun java.io.InputStream.readBounded(maxBytes: Int): ByteArray {
    val output = java.io.ByteArrayOutputStream()
    val buffer = ByteArray(8 * 1024)
    var total = 0
    while (true) {
        val count = read(buffer)
        if (count < 0) break
        total += count
        if (total > maxBytes) throw IOException("HTTP response is too large")
        output.write(buffer, 0, count)
    }
    return output.toByteArray()
}