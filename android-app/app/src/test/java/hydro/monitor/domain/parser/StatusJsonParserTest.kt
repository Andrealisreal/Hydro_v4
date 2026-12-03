package hydro.monitor.domain.parser

import kotlin.test.Test
import kotlin.test.assertEquals
import kotlin.test.assertTrue

class StatusJsonParserTest {

    private val parser = StatusJsonParser()

    @Test
    fun `happy path returns Success`() {
        val result = parser.parse("""{"schema_version": 1, "firmware": "0.1.1", "firmware_version": "0.1.1", "web_version": "0.2.0"}""")
        assertTrue(result is ParseResult.Success)
        assertEquals(1, (result as ParseResult.Success).value.schemaVersion)
    }

    @Test
    fun `unused settings and journal blocks are ignored`() {
        val result = parser.parse(
            """{
                "schema_version": 1,
                "firmware": "0.1.0",
                "settings": {"manual_stage": 2},
                "journal": {"bytes": 8192, "rotations": 3}
            }""".trimIndent(),
        )

        val status = (result as ParseResult.Success).value
        assertEquals("0.1.0", status.firmware)
    }

    @Test
    fun `invalid json fails with INVALID_JSON`() {
        val result = parser.parse("not json at all")
        assertEquals(ParseFailure.INVALID_JSON, (result as ParseResult.Failure).reason)
    }

    @Test
    fun `json array fails with INVALID_JSON`() {
        val result = parser.parse("""[1, 2, 3]""")
        assertEquals(ParseFailure.INVALID_JSON, (result as ParseResult.Failure).reason)
    }

    @Test
    fun `missing schema_version fails`() {
        val result = parser.parse("""{"firmware": "0.1.0"}""")
        assertEquals(ParseFailure.MISSING_SCHEMA_VERSION, (result as ParseResult.Failure).reason)
    }

    @Test
    fun `string schema_version fails as invalid type`() {
        val result = parser.parse("""{"schema_version": "1"}""")
        assertEquals(ParseFailure.INVALID_SCHEMA_VERSION, (result as ParseResult.Failure).reason)
    }

    @Test
    fun `float schema_version fails as invalid type`() {
        val result = parser.parse("""{"schema_version": 1.5}""")
        assertEquals(ParseFailure.INVALID_SCHEMA_VERSION, (result as ParseResult.Failure).reason)
    }

    @Test
    fun `unsupported schema_version fails`() {
        val result = parser.parse("""{"schema_version": 3}""")
        assertEquals(ParseFailure.UNSUPPORTED_SCHEMA_VERSION, (result as ParseResult.Failure).reason)
    }

    @Test
    fun `schema version 2 is supported`() {
        val result = parser.parse("""{"schema_version": 2, "firmware": "0.2.0"}""")
        assertTrue(result is ParseResult.Success)
        assertEquals(2, (result as ParseResult.Success).value.schemaVersion)
    }

    @Test
    fun `wrong field type inside a block fails with INVALID_JSON`() {
        val result = parser.parse("""{"schema_version": 1, "temperature": {"status": 42}}""")
        assertEquals(ParseFailure.INVALID_JSON, (result as ParseResult.Failure).reason)
    }

    @Test
    fun `empty payload fails with INVALID_JSON`() {
        assertEquals(ParseFailure.INVALID_JSON, (parser.parse("") as ParseResult.Failure).reason)
    }
}
