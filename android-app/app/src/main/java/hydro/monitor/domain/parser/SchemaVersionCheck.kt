package hydro.monitor.domain.parser

import kotlinx.serialization.json.JsonElement
import kotlinx.serialization.json.JsonObject
import kotlinx.serialization.json.JsonPrimitive

/** Shared helpers for validating the mandatory `schema_version` field. */
internal sealed interface SchemaVersionCheck {
    data object Missing : SchemaVersionCheck
    data object InvalidType : SchemaVersionCheck
    data class Present(val version: Int) : SchemaVersionCheck
}

internal fun JsonObject.checkSchemaVersion(): SchemaVersionCheck {
    val element = this["schema_version"] ?: return SchemaVersionCheck.Missing
    if (element !is JsonPrimitive || element.isString) return SchemaVersionCheck.InvalidType
    val version = element.content.toIntOrNull() ?: return SchemaVersionCheck.InvalidType
    return SchemaVersionCheck.Present(version)
}

internal fun JsonElement.asObjectOrNull(): JsonObject? = this as? JsonObject
