package hydro.monitor.domain.parser

import hydro.monitor.domain.model.HydroStatus
import kotlinx.serialization.SerializationException
import kotlinx.serialization.json.Json

/**
 * Decodes a retained status payload. Fails with a precise [ParseFailure]
 * when the payload is not valid for the supported schema; never throws.
 */
class StatusJsonParser(private val json: Json = DefaultJson) {

    fun parse(payload: String): ParseResult<HydroStatus> {
        val root = parseRootObject(payload) ?: return ParseResult.Failure(ParseFailure.INVALID_JSON)
        when (val check = root.checkSchemaVersion()) {
            is SchemaVersionCheck.Missing -> return ParseResult.Failure(ParseFailure.MISSING_SCHEMA_VERSION)
            is SchemaVersionCheck.InvalidType -> return ParseResult.Failure(ParseFailure.INVALID_SCHEMA_VERSION)
            is SchemaVersionCheck.Present ->
                if (!isSupportedStatusSchemaVersion(check.version)) {
                    return ParseResult.Failure(ParseFailure.UNSUPPORTED_SCHEMA_VERSION)
                }
        }
        return try {
            ParseResult.Success(json.decodeFromJsonElement(HydroStatus.serializer(), root))
        } catch (e: SerializationException) {
            ParseResult.Failure(ParseFailure.INVALID_JSON)
        }
    }
}
