package hydro.monitor.data.update

import hydro.monitor.domain.update.UpdateCatalog
import hydro.monitor.domain.update.UpdateCatalogCache
import hydro.monitor.domain.update.UpdateChannel
import java.io.File
import java.io.FileOutputStream
import java.nio.file.Files
import java.nio.file.StandardCopyOption
import kotlinx.serialization.SerializationException
import kotlinx.serialization.json.Json

/** Atomic cache of the last catalog that passed all verification steps. */
class FileUpdateCatalogCache(
    private val directory: File,
    private val json: Json = DefaultUpdateJson,
) : UpdateCatalogCache {
    override fun load(channel: UpdateChannel): UpdateCatalog? {
        val file = File(directory, "catalog-${channel.wireValue}.json")
        return try {
            if (!file.isFile) return null
            json.decodeFromString<UpdateCatalog>(file.readText(Charsets.UTF_8))
        } catch (_: Exception) {
            null
        }
    }

    override fun save(channel: UpdateChannel, catalog: UpdateCatalog): Boolean {
        if (!directory.exists() && !directory.mkdirs()) return false
        val finalFile = File(directory, "catalog-${channel.wireValue}.json")
        val temporaryFile = File(directory, "${finalFile.name}.part")
        return try {
            FileOutputStream(temporaryFile).use { output ->
                output.write(json.encodeToString(UpdateCatalog.serializer(), catalog).toByteArray(Charsets.UTF_8))
                output.fd.sync()
            }
            atomicReplace(temporaryFile, finalFile)
        } catch (_: Exception) {
            temporaryFile.delete()
            false
        }
    }

    private fun atomicReplace(source: File, target: File): Boolean {
        return try {
            Files.move(
                source.toPath(),
                target.toPath(),
                StandardCopyOption.ATOMIC_MOVE,
                StandardCopyOption.REPLACE_EXISTING,
            )
            true
        } catch (_: Exception) {
            false
        }
    }
}

private val DefaultUpdateJson = Json {
    ignoreUnknownKeys = true
    explicitNulls = false
}

/** Internal app storage for completed artifacts and their temporary `.part` files. */
class AppArtifactFileStore(private val directory: File) : ArtifactFileStore {
    override fun openPart(name: String): java.io.OutputStream {
        require(isSafeArtifactName(name)) { "Invalid artifact name" }
        if (!directory.exists() && !directory.mkdirs()) error("Cannot create artifact directory")
        return FileOutputStream(File(directory, "$name.part"), false)
    }

    override fun commitPart(name: String): Boolean {
        if (!isSafeArtifactName(name)) return false
        val part = File(directory, "$name.part")
        val target = File(directory, name)
        return try {
            Files.move(
                part.toPath(),
                target.toPath(),
                StandardCopyOption.ATOMIC_MOVE,
                StandardCopyOption.REPLACE_EXISTING,
            )
            true
        } catch (_: Exception) {
            false
        }
    }

    override fun deletePart(name: String) {
        if (isSafeArtifactName(name)) File(directory, "$name.part").delete()
    }

    private companion object {
        fun isSafeArtifactName(name: String): Boolean =
            name.isNotBlank() && name.length <= 128 &&
                name.all { it.isLetterOrDigit() || it == '.' || it == '-' || it == '_' }
    }
}