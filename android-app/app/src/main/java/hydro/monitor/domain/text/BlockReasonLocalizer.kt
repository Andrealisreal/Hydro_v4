package hydro.monitor.domain.text

import hydro.monitor.domain.model.BlockReason
import hydro.monitor.domain.model.HydroEvent

/**
 * Russian rendering of stable `pump_blocked` reason codes. Unknown codes
 * produce a generic text with the raw code preserved for diagnostics.
 */
object BlockReasonLocalizer {

    fun localize(reason: BlockReason, rawCode: String? = null): String = when (reason) {
        BlockReason.LOW_LEVEL_LATCHED -> "Защёлкнута авария низкого уровня"
        BlockReason.CRITICAL_I2C -> "Потерян модуль I2C (0x09 или 0x10)"
        BlockReason.TIME_UNRELIABLE -> "Время недостоверно"
        BlockReason.WINDOW_CLOSED -> "Окно полива закрыто"
        BlockReason.HOLD_ACTIVE -> "Действует удержание"
        BlockReason.PWM_ZERO -> "Нулевой уровень ШИМ"
        BlockReason.STAGE_DURATION_ZERO -> "Нулевая длительность стадии"
        BlockReason.RELAY_APPLY_FAILED -> "Сбой применения нагрузок"
        BlockReason.UNKNOWN -> rawCode?.let { "Неизвестная причина запрета ($it)" }
            ?: "Неизвестная причина запрета"
    }

    fun localizeEvent(event: HydroEvent): String =
        localize(event.blockReason ?: BlockReason.UNKNOWN, event.reason)
}
