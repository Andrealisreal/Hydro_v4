package hydro.monitor.domain.update

/** Validates catalog content before it can be shown as an available release. */
object UpdateCatalogValidator {
    fun isValid(catalog: UpdateCatalog): Boolean {
        if (catalog.channel.isBlank()) return false
        if (catalog.app != null && !isValidApp(catalog.app)) return false
        if (catalog.controller != null && !isValidController(catalog.controller)) return false
        return catalog.app != null || catalog.controller != null
    }

    private fun isValidApp(app: AppUpdateInfo): Boolean =
        app.versionCode > 0 && SemanticVersion.parse(app.versionName) != null

    private fun isValidController(controller: ControllerUpdateInfo): Boolean =
        controller.model.isNotBlank() &&
            SemanticVersion.parse(controller.firmwareVersion) != null &&
            SemanticVersion.parse(controller.webVersion) != null &&
            (controller.imageSize == null || controller.imageSize > 0)
}