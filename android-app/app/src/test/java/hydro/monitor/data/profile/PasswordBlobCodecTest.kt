package hydro.monitor.data.profile

import java.util.Base64
import kotlin.test.Test
import kotlin.test.assertEquals
import kotlin.test.assertFailsWith
import kotlin.test.assertNull

class PasswordBlobCodecTest {

    private fun iv(): ByteArray = ByteArray(PasswordBlobCodec.IV_LENGTH_BYTES) { it.toByte() }

    @Test
    fun `encode then decode round trips`() {
        val blob = PasswordBlobCodec.encode(iv(), "ciphertext".toByteArray())
        val (decodedIv, decodedCt) = PasswordBlobCodec.decode(blob)!!
        assertEquals("ciphertext".toByteArray().toList(), decodedCt.toList())
        assertEquals(iv().toList(), decodedIv.toList())
    }

    @Test
    fun `encode rejects wrong IV length`() {
        assertFailsWith<IllegalArgumentException> { PasswordBlobCodec.encode(ByteArray(8), "ct".toByteArray()) }
        assertFailsWith<IllegalArgumentException> { PasswordBlobCodec.encode(ByteArray(16), "ct".toByteArray()) }
    }

    @Test
    fun `encode rejects empty ciphertext`() {
        assertFailsWith<IllegalArgumentException> { PasswordBlobCodec.encode(iv(), ByteArray(0)) }
    }

    @Test
    fun `decode rejects malformed input`() {
        assertNull(PasswordBlobCodec.decode(""))
        assertNull(PasswordBlobCodec.decode("not-valid-base64!!!"))
        // Decodes successfully but is shorter than iv + 1 byte.
        assertNull(PasswordBlobCodec.decode(Base64.getEncoder().encodeToString("abc".toByteArray())))
    }
}