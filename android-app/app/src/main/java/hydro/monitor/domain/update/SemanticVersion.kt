package hydro.monitor.domain.update

/**
 * A SemVer 2.0.0 value used for product-version comparisons.
 * Build metadata is preserved for display but does not affect ordering.
 */
data class SemanticVersion(
    val major: Int,
    val minor: Int,
    val patch: Int,
    val preRelease: List<String> = emptyList(),
    val buildMetadata: List<String> = emptyList(),
) : Comparable<SemanticVersion> {
    override fun compareTo(other: SemanticVersion): Int {
        compareValuesBy(this, other, SemanticVersion::major, SemanticVersion::minor, SemanticVersion::patch)
            .takeIf { it != 0 }
            ?.let { return it }

        if (preRelease.isEmpty() && other.preRelease.isEmpty()) return 0
        if (preRelease.isEmpty()) return 1
        if (other.preRelease.isEmpty()) return -1

        val count = minOf(preRelease.size, other.preRelease.size)
        for (index in 0 until count) {
            val comparison = compareIdentifier(preRelease[index], other.preRelease[index])
            if (comparison != 0) return comparison
        }
        return preRelease.size.compareTo(other.preRelease.size)
    }

    override fun toString(): String {
        val core = "$major.$minor.$patch"
        val preReleaseSuffix = preRelease.takeIf { it.isNotEmpty() }?.joinToString(".")?.let { "-$it" }.orEmpty()
        val buildSuffix = buildMetadata.takeIf { it.isNotEmpty() }?.joinToString(".")?.let { "+$it" }.orEmpty()
        return core + preReleaseSuffix + buildSuffix
    }

    companion object {
        private val pattern = Regex(
            "^(0|[1-9]\\d*)\\.(0|[1-9]\\d*)\\.(0|[1-9]\\d*)" +
                "(?:-([0-9A-Za-z-]+(?:\\.[0-9A-Za-z-]+)*))?" +
                "(?:\\+([0-9A-Za-z-]+(?:\\.[0-9A-Za-z-]+)*))?$",
        )

        /** Parses a strict SemVer value, or returns null for malformed input. */
        fun parse(raw: String): SemanticVersion? {
            val match = pattern.matchEntire(raw) ?: return null
            val preRelease = match.groupValues[4].takeIf { it.isNotEmpty() }?.split('.').orEmpty()
            if (preRelease.any(::hasNumericLeadingZero)) return null

            return SemanticVersion(
                major = match.groupValues[1].toIntOrNull() ?: return null,
                minor = match.groupValues[2].toIntOrNull() ?: return null,
                patch = match.groupValues[3].toIntOrNull() ?: return null,
                preRelease = preRelease,
                buildMetadata = match.groupValues[5].takeIf { it.isNotEmpty() }?.split('.').orEmpty(),
            )
        }

        private fun hasNumericLeadingZero(identifier: String): Boolean =
            identifier.length > 1 && identifier.all(Char::isDigit) && identifier.startsWith('0')

        private fun compareIdentifier(left: String, right: String): Int {
            val leftIsNumeric = left.all(Char::isDigit)
            val rightIsNumeric = right.all(Char::isDigit)
            return when {
                leftIsNumeric && rightIsNumeric -> {
                    compareNumericIdentifiers(left, right)
                }
                leftIsNumeric -> -1
                rightIsNumeric -> 1
                else -> left.compareTo(right)
            }
        }

        private fun compareNumericIdentifiers(left: String, right: String): Int =
            left.length.compareTo(right.length).takeIf { it != 0 } ?: left.compareTo(right)
    }
}