package hydro.monitor.domain.update

/** Release channel exposed by the update screen. */
enum class UpdateChannel(val wireValue: String) {
    STABLE("stable"),
    BETA("beta"),
}

/** Result of loading a normalized catalog from any source. */
sealed interface UpdateCatalogResult {
    data class Success(
        val catalog: UpdateCatalog,
        val fromCache: Boolean = false,
    ) : UpdateCatalogResult

    data class Failure(val reason: UpdateCheckFailure) : UpdateCatalogResult
}

/** Transport-independent source of normalized update catalogs. */
interface UpdateCatalogSource {
    suspend fun load(channel: UpdateChannel): UpdateCatalogResult
}

/** Last verified catalog cache; implementations must use an atomic write. */
interface UpdateCatalogCache {
    fun load(channel: UpdateChannel): UpdateCatalog?

    fun save(channel: UpdateChannel, catalog: UpdateCatalog): Boolean
}