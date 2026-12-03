package hydro.monitor.domain.update

import kotlin.test.Test
import kotlin.test.assertEquals

class UpdateEvaluatorTest {
    @Test
    fun `app and controller artifact states start independently`() {
        val state = UpdateState(
            appArtifactState = UpdateArtifactState.READY,
            controllerArtifactState = UpdateArtifactState.DOWNLOADING,
        )

        assertEquals(UpdateArtifactState.READY, state.appArtifactState)
        assertEquals(UpdateArtifactState.DOWNLOADING, state.controllerArtifactState)
    }

    @Test
    fun `app candidate newer than installed is available`() {
        val candidate = AppUpdateInfo(versionName = "0.5.3", versionCode = 2)

        assertEquals(UpdateAvailability.AVAILABLE, UpdateEvaluator.app(1, candidate))
    }

    @Test
    fun `app same version is current and downgrade is blocked`() {
        val current = AppUpdateInfo(versionName = "0.5.2", versionCode = 1)
        val older = AppUpdateInfo(versionName = "0.5.1", versionCode = 2)

        assertEquals(UpdateAvailability.CURRENT, UpdateEvaluator.app(1, current))
        assertEquals(UpdateAvailability.DOWNGRADE_BLOCKED, UpdateEvaluator.app(3, older))
    }

    @Test
    fun `controller candidate compares firmware independently from web version`() {
        val candidate = ControllerUpdateInfo(
            model = "Piranha ESP32 v2",
            firmwareVersion = "0.1.2",
            webVersion = "0.2.1",
        )

        assertEquals(
            UpdateAvailability.AVAILABLE,
            UpdateEvaluator.controller("0.1.1", candidate),
        )
    }

    @Test
    fun `controller model mismatch is incompatible`() {
        val candidate = ControllerUpdateInfo(
            model = "Other board",
            firmwareVersion = "0.1.2",
            webVersion = "0.2.1",
        )

        assertEquals(
            UpdateAvailability.INCOMPATIBLE,
            UpdateEvaluator.controller("0.1.1", candidate, currentModel = "Piranha ESP32 v2"),
        )
    }

    @Test
    fun `invalid and missing controller versions are not treated as updates`() {
        val invalid = ControllerUpdateInfo(
            model = "Piranha ESP32 v2",
            firmwareVersion = "bad",
            webVersion = "0.2.1",
        )

        assertEquals(UpdateAvailability.NO_DATA, UpdateEvaluator.controller(null, invalid))
        assertEquals(UpdateAvailability.INVALID, UpdateEvaluator.controller("0.1.1", invalid))
    }
}