package hydro.monitor.domain.parser

import kotlinx.serialization.SerializationException
import kotlinx.serialization.json.Json
import kotlinx.serialization.json.JsonObject
import kotlinx.serialization.json.jsonObject

/** Parses the payload as a JSON object; returns null for any other input. */
internal fun parseRootObject(payload: String, json: Json = DefaultJson): JsonObject? {
    return try {
        json.parseToJsonElement(payload).asObjectOrNull()
    } catch (e: SerializationException) {
        null
    }
}
