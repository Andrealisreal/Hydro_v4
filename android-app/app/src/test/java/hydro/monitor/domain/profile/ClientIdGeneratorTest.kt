package hydro.monitor.domain.profile

import kotlin.random.Random
import kotlin.test.Test
import kotlin.test.assertEquals
import kotlin.test.assertNotEquals
import kotlin.test.assertTrue

class ClientIdGeneratorTest {

    @Test
    fun `generated id has contract prefix and 8 hex chars`() {
        val id = ClientIdGenerator.generate(Random(1))
        assertTrue(id.startsWith(ClientIdGenerator.PREFIX))
        assertEquals(ClientIdGenerator.PREFIX.length + 8, id.length)
        assertTrue(id.drop(ClientIdGenerator.PREFIX.length).all { it in "0123456789abcdef" })
    }

    @Test
    fun `generation is deterministic for the same seed`() {
        assertEquals(ClientIdGenerator.generate(Random(42)), ClientIdGenerator.generate(Random(42)))
    }

    @Test
    fun `different seeds produce different ids`() {
        assertNotEquals(ClientIdGenerator.generate(Random(1)), ClientIdGenerator.generate(Random(2)))
    }

    @Test
    fun `generated id passes client id validation`() {
        val id = ClientIdGenerator.generate(Random(7))
        assertTrue(ProfileValidator.isValidClientId(id))
    }
}