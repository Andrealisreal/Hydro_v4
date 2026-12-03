package hydro.monitor.data.profile

import java.util.Base64

/**
 * Wire format of the encrypted password blob: `base64(iv || ciphertext)` with a
 * fixed 12-byte GCM IV. Kept separate from the keystore access so the format is
 * unit-testable on the JVM without Android.
 */
object PasswordBlobCodec {

    const val IV_LENGTH_BYTES = 12

    fun encode(iv: ByteArray, ciphertext: ByteArray): String {
        require(iv.size == IV_LENGTH_BYTES) { "GCM IV must be $IV_LENGTH_BYTES bytes, got ${iv.size}" }
        require(ciphertext.isNotEmpty()) { "ciphertext must not be empty" }
        val joined = ByteArray(iv.size + ciphertext.size)
        System.arraycopy(iv, 0, joined, 0, iv.size)
        System.arraycopy(ciphertext, 0, joined, iv.size, ciphertext.size)
        return Base64.getEncoder().encodeToString(joined)
    }

    /** @return (iv, ciphertext) or null when the blob is malformed. */
    fun decode(blob: String): Pair<ByteArray, ByteArray>? = try {
        val joined = Base64.getDecoder().decode(blob)
        if (joined.size < IV_LENGTH_BYTES + 1) {
            null
        } else {
            joined.copyOfRange(0, IV_LENGTH_BYTES) to joined.copyOfRange(IV_LENGTH_BYTES, joined.size)
        }
    } catch (e: IllegalArgumentException) {
        null
    }
}
