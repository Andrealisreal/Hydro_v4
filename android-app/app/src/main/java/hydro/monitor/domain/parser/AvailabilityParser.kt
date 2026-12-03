package hydro.monitor.domain.parser

import hydro.monitor.domain.model.Availability
import kotlinx.serialization.json.Json
import kotlinx.serialization.json.JsonPrimitive
import kotlinx.serialization.json.jsonObject

/**
 * Decodes an availability payload ("online" / "offline"). Unknown values map
 * to [Availability.UNKNOWN] instead of failing, so future payloads stay safe.
 */
object AvailabilityParser {

    fun parse(payload: String): Availability {
        val value = try {
            val element = DefaultJson.parseToJsonElement(payload)
            if (element is JsonPrimitive) element.content else null
        } catch (e: Exception) {
            null
        }
        return Availability.fromWire(value?.trim().orEmpty())
    }
}
