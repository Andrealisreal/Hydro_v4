package hydro.monitor.domain.update

import kotlin.test.Test
import kotlin.test.assertEquals
import kotlin.test.assertNull

class UpdateChannelSelectionTest {
    @Test
    fun `selecting beta clears stable result and keeps beta selected`() {
        val selected = selectUpdateChannel(
            UpdateState(
                checkStatus = UpdateCheckStatus.READY,
                channel = UpdateChannel.STABLE,
                catalog = UpdateCatalog(catalogVersion = 1, channel = "stable"),
                failure = UpdateCheckFailure.NETWORK,
                lastCheckedAtMs = 123L,
                appArtifactState = UpdateArtifactState.READY,
                controllerArtifactState = UpdateArtifactState.FAILED,
                appProgressPercent = 100,
                controllerProgressPercent = 42,
                appArtifactName = "old.apk",
            ),
            UpdateChannel.BETA,
        )

        assertEquals(UpdateChannel.BETA, selected.channel)
        assertEquals(UpdateCheckStatus.NOT_CHECKED, selected.checkStatus)
        assertNull(selected.catalog)
        assertNull(selected.failure)
        assertNull(selected.lastCheckedAtMs)
        assertEquals(UpdateArtifactState.NOT_STARTED, selected.appArtifactState)
        assertEquals(UpdateArtifactState.NOT_STARTED, selected.controllerArtifactState)
        assertEquals(0, selected.appProgressPercent)
        assertEquals(0, selected.controllerProgressPercent)
        assertNull(selected.appArtifactName)
    }

    @Test
    fun `selecting current channel does not discard a verified result`() {
        val state = UpdateState(
            checkStatus = UpdateCheckStatus.READY,
            channel = UpdateChannel.BETA,
            catalog = UpdateCatalog(catalogVersion = 1, channel = "beta"),
        )

        assertEquals(state, selectUpdateChannel(state, UpdateChannel.BETA))
    }

    @Test
    fun `successful controller info check clears stale transfer failure`() {
        val state = UpdateState(
            controllerArtifactState = UpdateArtifactState.FAILED,
            controllerProgressPercent = 73,
        )

        val cleared = state.clearControllerTransferState()

        assertEquals(UpdateArtifactState.NOT_STARTED, cleared.controllerArtifactState)
        assertEquals(0, cleared.controllerProgressPercent)
    }
}