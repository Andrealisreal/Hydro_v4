#pragma once

#include <cstddef>

#include "hydro/update/update_session.hpp"

namespace hydro {
namespace update {

/// @brief Parse the controller manifest without allocating or accepting unknown products.
/// @param canonical_json Compact canonical JSON from the signed release asset.
/// @param signature_base64 Detached DER/X9.62 ECDSA signature in Base64.
/// @param out Parsed manifest; unchanged on failure.
/// @return false for malformed, incomplete, oversized or wrong-product manifests.
[[nodiscard]] bool parseControllerManifest(const char* canonical_json, const char* signature_base64,
                                           UpdateManifest& out) noexcept;

}  // namespace update
}  // namespace hydro