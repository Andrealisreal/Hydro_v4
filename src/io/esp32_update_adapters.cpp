#include "hydro/io/esp32_update_adapters.hpp"

#include <Arduino.h>
#include <cstring>
#include <esp_ota_ops.h>
#include <esp_partition.h>
#include <esp_system.h>

#include <mbedtls/base64.h>
#include <mbedtls/ecp.h>
#include <mbedtls/md.h>
#include <mbedtls/pk.h>
#include <mbedtls/sha256.h>

namespace hydro {
namespace io {
namespace {

constexpr char kSaltKey[] = "pin_salt";
constexpr char kHashKey[] = "pin_hash";
constexpr char kStateKey[] = "pin_state";
constexpr size_t kSaltLength = 16;
constexpr size_t kHashLength = 32;

bool validPin(const char* pin, size_t length) noexcept {
  if (pin == nullptr || length != update::kPinLength) {
    return false;
  }
  for (size_t index = 0; index < length; ++index) {
    if (pin[index] < '0' || pin[index] > '9') {
      return false;
    }
  }
  return true;
}

void toHex(const uint8_t* input, size_t length, char* output, size_t capacity) noexcept {
  static const char kHex[] = "0123456789abcdef";
  if (output == nullptr || capacity < length * 2U + 1U) {
    return;
  }
  for (size_t index = 0; index < length; ++index) {
    output[index * 2U] = kHex[(input[index] >> 4U) & 0x0FU];
    output[index * 2U + 1U] = kHex[input[index] & 0x0FU];
  }
  output[length * 2U] = '\0';
}

}  // namespace

PreferencesPinCredential::PreferencesPinCredential(const char* name_space) noexcept
    : _preferences(), _namespace_name(name_space), _opened(false), _read_only(false) {}

bool PreferencesPinCredential::begin(bool read_only) {
  if (_opened) {
    return _read_only == read_only || !_read_only;
  }
  _read_only = read_only;
  _opened = _preferences.begin(_namespace_name, read_only);
  return _opened;
}

bool PreferencesPinCredential::hashPin(const char* pin, size_t length, uint8_t* out,
                                       size_t out_length) noexcept {
  if (!validPin(pin, length) || out == nullptr || out_length != kHashLength || !_opened) {
    return false;
  }
  uint8_t salt[kSaltLength] = {};
  if (_preferences.getBytes(kSaltKey, salt, sizeof(salt)) != sizeof(salt)) {
    return false;
  }
  mbedtls_sha256_context context;
  mbedtls_sha256_init(&context);
  const bool ok =
      mbedtls_sha256_starts(&context, 0) == 0 &&
      mbedtls_sha256_update(&context, salt, sizeof(salt)) == 0 &&
      mbedtls_sha256_update(&context, reinterpret_cast<const uint8_t*>(pin), length) == 0 &&
      mbedtls_sha256_finish(&context, out) == 0;
  mbedtls_sha256_free(&context);
  return ok;
}

bool PreferencesPinCredential::provision(const char* pin, size_t length) noexcept {
  if (!_opened || _read_only || !validPin(pin, length) || hasProvisionedPin()) {
    return false;
  }
  return writePin(pin, length);
}

bool PreferencesPinCredential::replacePin(const char* pin, size_t length) noexcept {
  if (!_opened || _read_only || !validPin(pin, length) || !hasProvisionedPin()) {
    return false;
  }
  return writePin(pin, length);
}

bool PreferencesPinCredential::writePin(const char* pin, size_t length) noexcept {
  uint8_t salt[kSaltLength] = {};
  for (size_t index = 0; index < sizeof(salt); index += sizeof(uint32_t)) {
    const uint32_t random = esp_random();
    std::memcpy(&salt[index], &random,
                (sizeof(salt) - index) < sizeof(random) ? sizeof(salt) - index : sizeof(random));
  }
  uint8_t digest[kHashLength] = {};
  mbedtls_sha256_context context;
  mbedtls_sha256_init(&context);
  const bool hashed =
      mbedtls_sha256_starts(&context, 0) == 0 &&
      mbedtls_sha256_update(&context, salt, sizeof(salt)) == 0 &&
      mbedtls_sha256_update(&context, reinterpret_cast<const uint8_t*>(pin), length) == 0 &&
      mbedtls_sha256_finish(&context, digest) == 0;
  mbedtls_sha256_free(&context);
  const update::PinSecurityState state = {0, false, 0, 0};
  return hashed && _preferences.putBytes(kSaltKey, salt, sizeof(salt)) == sizeof(salt) &&
         _preferences.putBytes(kHashKey, digest, sizeof(digest)) == sizeof(digest) &&
         _preferences.putBytes(kStateKey, &state, sizeof(state)) == sizeof(state);
}

bool PreferencesPinCredential::hasProvisionedPin() noexcept {
  return _opened && _preferences.getBytesLength(kSaltKey) == kSaltLength &&
         _preferences.getBytesLength(kHashKey) == kHashLength;
}

bool PreferencesPinCredential::verify(const char* pin, size_t length) noexcept {
  uint8_t actual[kHashLength] = {};
  uint8_t expected[kHashLength] = {};
  if (!hashPin(pin, length, actual, sizeof(actual)) ||
      _preferences.getBytes(kHashKey, expected, sizeof(expected)) != sizeof(expected)) {
    return false;
  }
  return std::memcmp(actual, expected, sizeof(actual)) == 0;
}

bool PreferencesPinCredential::load(update::PinSecurityState& out) noexcept {
  if (!_opened) {
    return false;
  }
  const size_t length = _preferences.getBytes(kStateKey, &out, sizeof(out));
  if (length == 0) {
    out = update::PinSecurityState{0, false, 0, 0};
    return true;
  }
  return length == sizeof(out);
}

bool PreferencesPinCredential::save(const update::PinSecurityState& state) noexcept {
  if (!_opened || _read_only) {
    return false;
  }
  return _preferences.putBytes(kStateKey, &state, sizeof(state)) == sizeof(state);
}

bool Esp32NonceSource::fill(uint8_t* out, size_t length) noexcept {
  if (out == nullptr) {
    return false;
  }
  for (size_t index = 0; index < length; index += sizeof(uint32_t)) {
    const uint32_t random = esp_random();
    const size_t amount = (length - index) < sizeof(random) ? length - index : sizeof(random);
    std::memcpy(&out[index], &random, amount);
  }
  return true;
}

Esp32OtaImageSink::Esp32OtaImageSink() noexcept
    : _partition(nullptr),
      _handle(0),
      _expected_size(0),
      _written_size(0),
      _open(false),
      _finished(false),
      _digest{},
      _sha_context{},
      _sha_initialized(false) {}

uint32_t Esp32OtaImageSink::maxImageSize() const noexcept {
  const esp_partition_t* partition = esp_ota_get_next_update_partition(nullptr);
  return partition == nullptr ? 0U : partition->size;
}

bool Esp32OtaImageSink::begin(uint32_t image_size) noexcept {
  abort();
  const esp_partition_t* partition = esp_ota_get_next_update_partition(nullptr);
  if (partition == nullptr || image_size == 0 || image_size > partition->size) {
    return false;
  }
  esp_ota_handle_t handle = 0;
  if (esp_ota_begin(partition, image_size, &handle) != ESP_OK) {
    return false;
  }
  mbedtls_sha256_init(&_sha_context);
  if (mbedtls_sha256_starts(&_sha_context, 0) != 0) {
    mbedtls_sha256_free(&_sha_context);
    esp_ota_abort(handle);
    return false;
  }
  _partition = partition;
  _handle = handle;
  _expected_size = image_size;
  _written_size = 0;
  _open = true;
  _finished = false;
  _sha_initialized = true;
  return true;
}

bool Esp32OtaImageSink::write(const uint8_t* data, size_t length) noexcept {
  if (!_open || _finished || data == nullptr || length == 0 ||
      length > static_cast<size_t>(_expected_size - _written_size)) {
    return false;
  }
  if (esp_ota_write(_handle, data, length) != ESP_OK) {
    return false;
  }
  if (!_sha_initialized || mbedtls_sha256_update(&_sha_context, data, length) != 0) {
    return false;
  }
  _written_size += static_cast<uint32_t>(length);
  return true;
}

bool Esp32OtaImageSink::finish(char* out_sha256, size_t out_capacity) noexcept {
  if (!_open || _finished || _written_size != _expected_size || out_sha256 == nullptr ||
      out_capacity < update::kUpdateHashLength) {
    return false;
  }
  if (!_sha_initialized || mbedtls_sha256_finish(&_sha_context, _digest) != 0 ||
      esp_ota_end(_handle) != ESP_OK) {
    abort();
    return false;
  }
  toHex(_digest, sizeof(_digest), out_sha256, out_capacity);
  mbedtls_sha256_free(&_sha_context);
  _sha_initialized = false;
  _finished = true;
  return true;
}

bool Esp32OtaImageSink::activate() noexcept {
  if (!_finished || _partition == nullptr) {
    return false;
  }
  return esp_ota_set_boot_partition(static_cast<const esp_partition_t*>(_partition)) == ESP_OK;
}

void Esp32OtaImageSink::clear() noexcept {
  _partition = nullptr;
  _handle = 0;
  _expected_size = 0;
  _written_size = 0;
  _open = false;
  _finished = false;
  std::memset(_digest, 0, sizeof(_digest));
}

void Esp32OtaImageSink::abort() noexcept {
  if (_open && !_finished) {
    esp_ota_abort(_handle);
  }
  if (_sha_initialized) {
    mbedtls_sha256_free(&_sha_context);
    _sha_initialized = false;
  }
  clear();
}

Esp32PackageVerifier::Esp32PackageVerifier(const char* public_key_base64) noexcept
    : _public_key_base64(public_key_base64) {}

bool Esp32PackageVerifier::keyConfigured() const noexcept {
  return _public_key_base64 != nullptr && _public_key_base64[0] != '\0';
}

bool Esp32PackageVerifier::verifyManifest(const update::UpdateManifest& manifest) noexcept {
  if (!keyConfigured() || manifest.canonical_json[0] == '\0' ||
      manifest.signature_base64[0] == '\0') {
    return false;
  }
  uint8_t digest[32] = {};
  mbedtls_sha256_context hash_context;
  mbedtls_sha256_init(&hash_context);
  const size_t canonical_length = std::strlen(manifest.canonical_json);
  const bool hashed = mbedtls_sha256_starts(&hash_context, 0) == 0 &&
                      mbedtls_sha256_update(
                          &hash_context, reinterpret_cast<const uint8_t*>(manifest.canonical_json),
                          canonical_length) == 0 &&
                      mbedtls_sha256_finish(&hash_context, digest) == 0;
  mbedtls_sha256_free(&hash_context);
  if (!hashed) {
    return false;
  }

  uint8_t public_key[160] = {};
  size_t public_key_length = 0;
  if (mbedtls_base64_decode(public_key, sizeof(public_key), &public_key_length,
                            reinterpret_cast<const uint8_t*>(_public_key_base64),
                            std::strlen(_public_key_base64)) != 0) {
    return false;
  }
  uint8_t signature[96] = {};
  size_t signature_length = 0;
  if (mbedtls_base64_decode(signature, sizeof(signature), &signature_length,
                            reinterpret_cast<const uint8_t*>(manifest.signature_base64),
                            std::strlen(manifest.signature_base64)) != 0) {
    return false;
  }
  mbedtls_pk_context key;
  mbedtls_pk_init(&key);
  const bool valid = mbedtls_pk_parse_public_key(&key, public_key, public_key_length) == 0 &&
                     mbedtls_pk_verify(&key, MBEDTLS_MD_SHA256, digest, sizeof(digest), signature,
                                       signature_length) == 0;
  mbedtls_pk_free(&key);
  return valid;
}

bool Esp32PackageVerifier::verifyImageHash(const char* expected_sha256,
                                           const char* actual_sha256) noexcept {
  return expected_sha256 != nullptr && actual_sha256 != nullptr &&
         std::strlen(expected_sha256) == 64U && std::strlen(actual_sha256) == 64U &&
         strcasecmp(expected_sha256, actual_sha256) == 0;
}

}  // namespace io
}  // namespace hydro