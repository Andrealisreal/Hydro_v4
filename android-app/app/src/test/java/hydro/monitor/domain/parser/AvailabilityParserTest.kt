package hydro.monitor.domain.parser

import hydro.monitor.domain.model.Availability
import kotlin.test.Test
import kotlin.test.assertEquals

class AvailabilityParserTest {

    @Test
    fun `online payload maps to ONLINE`() {
        assertEquals(Availability.ONLINE, AvailabilityParser.parse("\"online\""))
    }

    @Test
    fun `offline payload maps to OFFLINE`() {
        assertEquals(Availability.OFFLINE, AvailabilityParser.parse("\"offline\""))
    }

    @Test
    fun `bare word payload maps correctly`() {
        assertEquals(Availability.ONLINE, AvailabilityParser.parse("online"))
        assertEquals(Availability.OFFLINE, AvailabilityParser.parse("offline"))
    }

    @Test
    fun `unknown payload maps to UNKNOWN`() {
        assertEquals(Availability.UNKNOWN, AvailabilityParser.parse("\"rebooting\""))
        assertEquals(Availability.UNKNOWN, AvailabilityParser.parse(""))
        assertEquals(Availability.UNKNOWN, AvailabilityParser.parse("not json"))
        assertEquals(Availability.UNKNOWN, AvailabilityParser.parse("""{"state": "online"}"""))
    }

    @Test
    fun `whitespace is trimmed`() {
        assertEquals(Availability.ONLINE, AvailabilityParser.parse("  \"online\"  "))
    }
}
