package hydro.monitor.domain.parser

import hydro.monitor.domain.model.HydroEvent
import kotlinx.serialization.SerializationException
import kotlinx.serialization.json.Json

/**
 * Decodes a single event payload. `schema_version`, `event_id` and
 * `device_id` are mandatory per the MQTT contract; unknown `type`/`reason`
 * values are kept as raw strings on the model and never fail the parse.
 */
class EventJsonParser(private val json: Json = DefaultJson) {

    fun parse(payload: String): ParseResult<HydroEvent> {
        val root = parseRootObject(payload) ?: return ParseResult.Failure(ParseFailure.INVALID_JSON)
        when (val check = root.checkSchemaVersion()) {
            is SchemaVersionCheck.Missing -> return ParseResult.Failure(ParseFailure.MISSING_SCHEMA_VERSION)
            is SchemaVersionCheck.InvalidType -> return ParseResult.Failure(ParseFailure.INVALID_SCHEMA_VERSION)
            is SchemaVersionCheck.Present ->
                if (check.version != SUPPORTED_SCHEMA_VERSION) {
                    return ParseResult.Failure(ParseFailure.UNSUPPORTED_SCHEMA_VERSION)
                }
        }
        if (!root.containsKey("event_id")) return ParseResult.Failure(ParseFailure.MISSING_EVENT_ID)
        if (!root.containsKey("device_id")) return ParseResult.Failure(ParseFailure.MISSING_DEVICE_ID)
        return try {
            ParseResult.Success(json.decodeFromJsonElement(HydroEvent.serializer(), root))
        } catch (e: SerializationException) {
            ParseResult.Failure(ParseFailure.INVALID_JSON)
        }
    }
}
