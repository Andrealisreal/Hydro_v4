package hydro.monitor.domain.profile

import kotlin.test.Test
import kotlin.test.assertEquals

class TopicLayoutTest {

    private val root = "hydro"
    private val device = "hydro-01"

    @Test
    fun `topics follow the contract layout`() {
        assertEquals("hydro/hydro-01/availability", TopicLayout.availabilityTopic(root, device))
        assertEquals("hydro/hydro-01/status", TopicLayout.statusTopic(root, device))
        assertEquals("hydro/hydro-01/events/#", TopicLayout.eventsFilter(root, device))
    }

    @Test
    fun `subscribe filters cover availability status and all events`() {
        assertEquals(
            listOf("hydro/hydro-01/availability", "hydro/hydro-01/status", "hydro/hydro-01/events/#"),
            TopicLayout.subscribeFilters(root, device),
        )
    }

    @Test
    fun `classify routes exact and event topics`() {
        assertEquals(TopicKind.AVAILABILITY, TopicLayout.classify(root, device, "hydro/hydro-01/availability"))
        assertEquals(TopicKind.STATUS, TopicLayout.classify(root, device, "hydro/hydro-01/status"))
        assertEquals(TopicKind.EVENT, TopicLayout.classify(root, device, "hydro/hydro-01/events/pump"))
        assertEquals(TopicKind.EVENT, TopicLayout.classify(root, device, "hydro/hydro-01/events/i2c"))
    }

    @Test
    fun `classify ignores foreign and command topics`() {
        assertEquals(TopicKind.OTHER, TopicLayout.classify(root, device, "hydro/hydro-02/status"))
        assertEquals(TopicKind.OTHER, TopicLayout.classify(root, device, "hydro/hydro-01/command/set"))
        assertEquals(TopicKind.OTHER, TopicLayout.classify(root, device, "hydro/hydro-01/events"))
        assertEquals(TopicKind.OTHER, TopicLayout.classify(root, device, "$root/other"))
    }
}