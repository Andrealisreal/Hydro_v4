package hydro.monitor.domain.parser

import kotlin.test.Test
import kotlin.test.assertEquals
import kotlin.test.assertIs

class UpdateCatalogParserTest {
    private val parser = UpdateCatalogParser()

    @Test
    fun `valid catalog decodes app controller and release notes`() {
        val result = parser.parse(
            """
            {
              "catalog_version": 1,
              "generated_at": "2026-11-28T12:00:00Z",
              "channel": "stable",
              "app": {
                "version_name": "0.5.3",
                "version_code": 2,
                "release_notes": ["Добавлен экран обновлений"]
              },
              "controller": {
                "model": "Piranha ESP32 v2",
                "firmware_version": "0.1.2",
                "web_version": "0.2.1",
                "release_notes": ["Исправлен датчик температуры"]
              }
            }
            """.trimIndent(),
        )

        val catalog = (result as UpdateCatalogParseResult.Success).value
        assertEquals("0.5.3", catalog.app?.versionName)
        assertEquals("0.1.2", catalog.controller?.firmwareVersion)
        assertEquals(listOf("Добавлен экран обновлений"), catalog.app?.releaseNotes)
    }

    @Test
    fun `unknown fields are ignored`() {
        val result = parser.parse(
            """{
                "catalog_version": 1,
                "channel": "stable",
                "future_field": true,
                "app": {"version_name": "0.5.3", "version_code": 2, "future": "ignored"}
            }""",
        )

        assertIs<UpdateCatalogParseResult.Success>(result)
    }

    @Test
    fun `malformed json is rejected`() {
        val result = parser.parse("not a catalog")

        assertEquals(UpdateCatalogParseFailure.INVALID_JSON, (result as UpdateCatalogParseResult.Failure).reason)
    }

    @Test
    fun `unsupported catalog version is rejected`() {
        val result = parser.parse(
            """{"catalog_version": 2, "app": {"version_name": "0.5.3", "version_code": 2}}""",
        )

        assertEquals(
            UpdateCatalogParseFailure.UNSUPPORTED_CATALOG_VERSION,
            (result as UpdateCatalogParseResult.Failure).reason,
        )
    }

    @Test
    fun `catalog without product entries is rejected`() {
        val result = parser.parse("""{"catalog_version": 1, "channel": "stable"}""")

        assertEquals(UpdateCatalogParseFailure.INVALID_CONTENT, (result as UpdateCatalogParseResult.Failure).reason)
    }

    @Test
    fun `invalid release version is rejected`() {
        val result = parser.parse(
            """{"catalog_version": 1, "app": {"version_name": "latest", "version_code": 2}}""",
        )

        assertEquals(UpdateCatalogParseFailure.INVALID_CONTENT, (result as UpdateCatalogParseResult.Failure).reason)
    }
}