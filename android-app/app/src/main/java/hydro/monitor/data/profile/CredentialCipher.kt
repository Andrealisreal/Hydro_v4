package hydro.monitor.data.profile

/**
 * Encrypts/decrypts the MQTT password. Implementations must never leak
 * plaintext into logs or into the [ProfileRepository] disk representation.
 */
interface CredentialCipher {
    fun encrypt(plain: String): String

    /** @return decrypted value or null when the key/blob is unavailable. */
    fun decrypt(blob: String): String?
}
