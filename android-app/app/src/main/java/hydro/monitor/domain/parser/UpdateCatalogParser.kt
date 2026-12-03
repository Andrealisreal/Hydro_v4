package hydro.monitor.domain.parser

import hydro.monitor.domain.update.SUPPORTED_UPDATE_CATALOG_VERSION
import hydro.monitor.domain.update.UpdateCatalog
import hydro.monitor.domain.update.UpdateCatalogValidator
import kotlinx.serialization.SerializationException
import kotlinx.serialization.json.Json

sealed interface UpdateCatalogParseResult {
    data class Success(val value: UpdateCatalog) : UpdateCatalogParseResult
    data class Failure(val reason: UpdateCatalogParseFailure) : UpdateCatalogParseResult
}

enum class UpdateCatalogParseFailure {
    INVALID_JSON,
    UNSUPPORTED_CATALOG_VERSION,
    INVALID_CONTENT,
}

/** Parses the normalized catalog independently from its GitHub transport. */
class UpdateCatalogParser(private val json: Json = DefaultJson) {
    fun parse(payload: String): UpdateCatalogParseResult {
        val catalog = try {
            json.decodeFromString<UpdateCatalog>(payload)
        } catch (_: SerializationException) {
            return UpdateCatalogParseResult.Failure(UpdateCatalogParseFailure.INVALID_JSON)
        }

        if (catalog.catalogVersion != SUPPORTED_UPDATE_CATALOG_VERSION) {
            return UpdateCatalogParseResult.Failure(UpdateCatalogParseFailure.UNSUPPORTED_CATALOG_VERSION)
        }
        if (!UpdateCatalogValidator.isValid(catalog)) {
            return UpdateCatalogParseResult.Failure(UpdateCatalogParseFailure.INVALID_CONTENT)
        }
        return UpdateCatalogParseResult.Success(catalog)
    }
}