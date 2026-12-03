package hydro.monitor.domain.update

import kotlin.test.Test
import kotlin.test.assertEquals
import kotlin.test.assertNull
import kotlin.test.assertTrue

class SemanticVersionTest {
    @Test
    fun `parse preserves valid version and build metadata`() {
        val version = SemanticVersion.parse("1.2.3-rc.1+build.7")

        assertEquals("1.2.3-rc.1+build.7", version.toString())
        assertEquals(1, version?.major)
        assertEquals(listOf("rc", "1"), version?.preRelease)
    }

    @Test
    fun `stable version is newer than prerelease`() {
        val stable = SemanticVersion.parse("1.0.0")!!
        val releaseCandidate = SemanticVersion.parse("1.0.0-rc.1")!!

        assertTrue(stable > releaseCandidate)
    }

    @Test
    fun `numeric prerelease identifiers use numeric ordering`() {
        val first = SemanticVersion.parse("1.0.0-alpha.2")!!
        val second = SemanticVersion.parse("1.0.0-alpha.10")!!

        assertTrue(first < second)
    }

    @Test
    fun `build metadata does not change ordering`() {
        assertEquals(
            0,
            SemanticVersion.parse("1.2.3+one")!!.compareTo(SemanticVersion.parse("1.2.3+two")!!),
        )
    }

    @Test
    fun `leading zero and malformed values are rejected`() {
        assertNull(SemanticVersion.parse("01.2.3"))
        assertNull(SemanticVersion.parse("1.2.3-alpha.01"))
        assertNull(SemanticVersion.parse("1.2"))
        assertNull(SemanticVersion.parse(" 1.2.3"))
    }
}