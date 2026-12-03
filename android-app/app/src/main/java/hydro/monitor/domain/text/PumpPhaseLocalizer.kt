package hydro.monitor.domain.text

/**
 * Russian rendering of `automation.pump_phase` wire values
 * ("idle" / "running" / "paused"). Unknown values are shown verbatim.
 */
object PumpPhaseLocalizer {

    fun localize(wire: String?): String = when (wire) {
        "idle" -> "Ожидание"
        "running" -> "Работает"
        "paused" -> "Пауза"
        null -> "Нет данных"
        else -> wire
    }
}
