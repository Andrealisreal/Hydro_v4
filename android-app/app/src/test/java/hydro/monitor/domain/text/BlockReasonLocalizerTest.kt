package hydro.monitor.domain.text

import hydro.monitor.domain.model.BlockReason
import kotlin.test.Test
import kotlin.test.assertEquals
import kotlin.test.assertTrue

class BlockReasonLocalizerTest {

    @Test
    fun `all confirmed codes have Russian text`() {
        val localizer = BlockReasonLocalizer
        assertEquals("Защёлкнута авария низкого уровня", localizer.localize(BlockReason.LOW_LEVEL_LATCHED))
        assertEquals("Потерян модуль I2C (0x09 или 0x10)", localizer.localize(BlockReason.CRITICAL_I2C))
        assertEquals("Время недостоверно", localizer.localize(BlockReason.TIME_UNRELIABLE))
        assertEquals("Окно полива закрыто", localizer.localize(BlockReason.WINDOW_CLOSED))
        assertEquals("Действует удержание", localizer.localize(BlockReason.HOLD_ACTIVE))
        assertEquals("Нулевой уровень ШИМ", localizer.localize(BlockReason.PWM_ZERO))
        assertEquals("Нулевая длительность стадии", localizer.localize(BlockReason.STAGE_DURATION_ZERO))
        assertEquals("Сбой применения нагрузок", localizer.localize(BlockReason.RELAY_APPLY_FAILED))
    }

    @Test
    fun `unknown code shows generic text with raw code`() {
        assertEquals(
            "Неизвестная причина запрета (brand_new_code)",
            BlockReasonLocalizer.localize(BlockReason.UNKNOWN, "brand_new_code"),
        )
    }

    @Test
    fun `unknown code without raw value shows generic text only`() {
        assertEquals("Неизвестная причина запрета", BlockReasonLocalizer.localize(BlockReason.UNKNOWN))
    }

    @Test
    fun `pump phase localization covers all wire values`() {
        assertEquals("Ожидание", PumpPhaseLocalizer.localize("idle"))
        assertEquals("Работает", PumpPhaseLocalizer.localize("running"))
        assertEquals("Пауза", PumpPhaseLocalizer.localize("paused"))
        assertEquals("Нет данных", PumpPhaseLocalizer.localize(null))
        assertEquals("future_phase", PumpPhaseLocalizer.localize("future_phase"))
    }

    @Test
    fun `localizeEvent picks the reason from the event`() {
        val event = hydro.monitor.domain.model.HydroEvent(
            schemaVersion = 1,
            eventId = 1,
            deviceId = "hydro-01",
            type = "pump_blocked",
            reason = "pwm_zero",
        )
        val text = BlockReasonLocalizer.localizeEvent(event)
        assertTrue(text.contains("ШИМ"))
    }
}