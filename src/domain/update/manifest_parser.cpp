#include "hydro/update/manifest_parser.hpp"

#include <cstdint>
#include <cstdio>
#include <cstring>

namespace hydro {
namespace update {
namespace {

bool copyJsonString(const char* json, const char* key, char* out, size_t capacity) noexcept {
  if (json == nullptr || key == nullptr || out == nullptr || capacity == 0) {
    return false;
  }
  char needle[64] = {};
  const int written = std::snprintf(needle, sizeof(needle), "\"%s\"", key);
  if (written <= 0 || static_cast<size_t>(written) >= sizeof(needle)) {
    return false;
  }
  const char* found = std::strstr(json, needle);
  if (found == nullptr) {
    return false;
  }
  const char* colon = std::strchr(found + written, ':');
  if (colon == nullptr) {
    return false;
  }
  const char* start = colon + 1;
  while (*start == ' ' || *start == '\t' || *start == '\r' || *start == '\n') {
    ++start;
  }
  if (*start != '"') {
    return false;
  }
  ++start;
  size_t length = 0;
  while (start[length] != '\0' && start[length] != '"') {
    // Canonical release fields are ASCII; reject escapes rather than silently
    // interpreting a different byte sequence than the signed JSON.
    if (start[length] == '\\') {
      return false;
    }
    ++length;
  }
  if (start[length] != '"' || length == 0 || length >= capacity) {
    return false;
  }
  std::memcpy(out, start, length);
  out[length] = '\0';
  return true;
}

bool copyOptionalJsonString(const char* json, const char* key, char* out,
                            size_t capacity) noexcept {
  const char* found = std::strstr(json, key);
  if (found == nullptr) {
    out[0] = '\0';
    return true;
  }
  return copyJsonString(json, key, out, capacity);
}

bool readUnsigned(const char* json, const char* key, uint32_t& out) noexcept {
  char needle[64] = {};
  const int written = std::snprintf(needle, sizeof(needle), "\"%s\"", key);
  if (written <= 0 || static_cast<size_t>(written) >= sizeof(needle)) {
    return false;
  }
  const char* found = std::strstr(json, needle);
  if (found == nullptr) {
    return false;
  }
  const char* colon = std::strchr(found + written, ':');
  if (colon == nullptr) {
    return false;
  }
  const char* value = colon + 1;
  while (*value == ' ' || *value == '\t' || *value == '\r' || *value == '\n') {
    ++value;
  }
  if (*value < '0' || *value > '9') {
    return false;
  }
  uint32_t number = 0;
  while (*value >= '0' && *value <= '9') {
    const uint32_t digit = static_cast<uint32_t>(*value - '0');
    if (number > (0xFFFFFFFFu - digit) / 10u) {
      return false;
    }
    number = number * 10u + digit;
    ++value;
  }
  out = number;
  return true;
}

}  // namespace

bool parseControllerManifest(const char* canonical_json, const char* signature_base64,
                             UpdateManifest& out) noexcept {
  if (canonical_json == nullptr || signature_base64 == nullptr || canonical_json[0] == '\0' ||
      signature_base64[0] == '\0') {
    return false;
  }
  const size_t json_length = std::strlen(canonical_json);
  if (json_length >= kCanonicalManifestLength ||
      std::strlen(signature_base64) >= kManifestSignatureLength) {
    return false;
  }

  UpdateManifest parsed{};
  uint32_t manifest_version = 0;
  uint32_t image_size = 0;
  uint32_t protocol = 0;
  if (!readUnsigned(canonical_json, "manifest_version", manifest_version) ||
      !readUnsigned(canonical_json, "image_size", image_size) ||
      !readUnsigned(canonical_json, "update_protocol_version", protocol) ||
      manifest_version != 1U || image_size == 0 || protocol == 0 || protocol > 0xFFFFU ||
      !copyJsonString(canonical_json, "product", parsed.product, sizeof(parsed.product)) ||
      !copyJsonString(canonical_json, "model", parsed.model, sizeof(parsed.model)) ||
      !copyJsonString(canonical_json, "hardware_revision", parsed.hardware_revision,
                      sizeof(parsed.hardware_revision)) ||
      !copyJsonString(canonical_json, "firmware_version", parsed.firmware_version,
                      sizeof(parsed.firmware_version)) ||
      !copyJsonString(canonical_json, "web_version", parsed.web_version,
                      sizeof(parsed.web_version)) ||
      !copyJsonString(canonical_json, "release_tag", parsed.release_tag,
                      sizeof(parsed.release_tag)) ||
      !copyJsonString(canonical_json, "sha256", parsed.sha256, sizeof(parsed.sha256)) ||
      !copyOptionalJsonString(canonical_json, "min_allowed_firmware_version",
                              parsed.min_allowed_firmware_version,
                              sizeof(parsed.min_allowed_firmware_version)) ||
      std::strcmp(parsed.product, "hydro-controller") != 0 || std::strlen(parsed.sha256) != 64U) {
    return false;
  }
  parsed.manifest_version = static_cast<uint8_t>(manifest_version);
  parsed.image_size = image_size;
  parsed.update_protocol_version = static_cast<uint16_t>(protocol);
  std::memcpy(parsed.canonical_json, canonical_json, json_length + 1U);
  std::strncpy(parsed.signature_base64, signature_base64, sizeof(parsed.signature_base64) - 1U);
  parsed.signature_base64[sizeof(parsed.signature_base64) - 1U] = '\0';
  out = parsed;
  return true;
}

}  // namespace update
}  // namespace hydro