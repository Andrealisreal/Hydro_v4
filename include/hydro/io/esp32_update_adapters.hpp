#pragma once

#include <Preferences.h>
#include <cstddef>
#include <cstdint>

#include "hydro/update/update_session.hpp"

#include <mbedtls/sha256.h>

namespace hydro {
namespace io {

/// @brief ESP32/NVS implementation of the persistent PIN credential and lock state.
class PreferencesPinCredential final : public update::PinCredentialVerifier,
                                       public update::PinSecurityStore {
public:
  /// @brief Create an adapter; NVS is opened later from setup().
  explicit PreferencesPinCredential(const char* name_space = "hydro_update") noexcept;

  /// @brief Open the NVS namespace.
  [[nodiscard]] bool begin(bool read_only = false);

  /// @brief Provision a new six-digit PIN and reset lock counters.
  /// @details The first complete credential is write-once. The plaintext PIN is
  /// used only for this call and is never logged.
  [[nodiscard]] bool provision(const char* pin, size_t length) noexcept;

  /// @brief Проверить, задан ли полный PIN в NVS.
  [[nodiscard]] bool hasProvisionedPin() noexcept;

  /// @brief Заменить PIN после проверки старого PIN общей rate-limit логикой.
  /// @details Открытый новый PIN используется только для этой операции и не
  /// выводится в журнал.
  [[nodiscard]] bool replacePin(const char* pin, size_t length) noexcept;

  [[nodiscard]] bool verify(const char* pin, size_t length) noexcept override;
  [[nodiscard]] bool load(update::PinSecurityState& out) noexcept override;
  [[nodiscard]] bool save(const update::PinSecurityState& state) noexcept override;

private:
  [[nodiscard]] bool hashPin(const char* pin, size_t length, uint8_t* out,
                             size_t out_length) noexcept;
  [[nodiscard]] bool writePin(const char* pin, size_t length) noexcept;

  Preferences _preferences;
  const char* _namespace_name;
  bool _opened;
  bool _read_only;
};

/// @brief ESP32 hardware-random nonce source.
class Esp32NonceSource final : public update::NonceSource {
public:
  [[nodiscard]] bool fill(uint8_t* out, size_t length) noexcept override;
};

/// @brief Streaming writer for the inactive ESP32 OTA partition.
class Esp32OtaImageSink final : public update::ImageSink {
public:
  Esp32OtaImageSink() noexcept;

  [[nodiscard]] uint32_t maxImageSize() const noexcept override;
  [[nodiscard]] bool begin(uint32_t image_size) noexcept override;
  [[nodiscard]] bool write(const uint8_t* data, size_t length) noexcept override;
  [[nodiscard]] bool finish(char* out_sha256, size_t out_capacity) noexcept override;
  [[nodiscard]] bool activate() noexcept override;
  void abort() noexcept override;

private:
  void clear() noexcept;

  const void* _partition;
  uint32_t _handle;
  uint32_t _expected_size;
  uint32_t _written_size;
  bool _open;
  bool _finished;
  uint8_t _digest[32];
  mbedtls_sha256_context _sha_context;
  bool _sha_initialized;
};

/// @brief mbedTLS verifier for canonical manifest signatures and image hashes.
class Esp32PackageVerifier final : public update::PackageVerifier {
public:
  /// @param public_key_base64 DER/X.509 EC public key; empty disables verification.
  explicit Esp32PackageVerifier(const char* public_key_base64) noexcept;

  [[nodiscard]] bool keyConfigured() const noexcept override;
  [[nodiscard]] bool verifyManifest(const update::UpdateManifest& manifest) noexcept override;
  [[nodiscard]] bool verifyImageHash(const char* expected_sha256,
                                     const char* actual_sha256) noexcept override;

private:
  const char* _public_key_base64;
};

}  // namespace io
}  // namespace hydro