#pragma once

#include <cstddef>
#include <cstdint>

namespace hydro {
namespace net {

/// @brief Maximum number of stored Wi-Fi station profiles.
constexpr uint8_t kWifiMaxProfiles = 4;

/// @brief Maximum SSID length including the terminating zero.
constexpr size_t kWifiSsidLength = 33;

/// @brief Maximum WPA2 password length including the terminating zero.
constexpr size_t kWifiPasswordLength = 65;

/// @brief Factory password used by the first provisioning access point.
constexpr char kDefaultWifiApPassword[] = "12345678";

/// @brief One station profile stored in NVS.
struct WifiProfile {
  char ssid[kWifiSsidLength];
  char password[kWifiPasswordLength];
};

/// @brief Complete Wi-Fi configuration.
struct WifiSettings {
  uint16_t schema_version;
  uint8_t profile_count;
  WifiProfile profiles[kWifiMaxProfiles];
  char ap_password[kWifiPasswordLength];
};

/// @brief Reason why a Wi-Fi configuration was rejected.
enum class WifiValidationError : uint8_t {
  kNone = 0,
  kSchemaVersion,
  kProfileCount,
  kSsid,
  kPassword,
  kDuplicateSsid,
  kApPassword,
};

/// @brief Result of parsing the persisted Wi-Fi block.
enum class WifiDecodeStatus : uint8_t {
  kOk = 0,
  kNotEnoughData,
  kBadMagic,
  kUnsupportedVersion,
  kBadLength,
  kBadCrc,
  kInvalid,
};

/// @brief Fill a configuration with a safe first-boot state.
void setWifiDefaults(WifiSettings& settings) noexcept;

/// @brief Validate station profiles and the SoftAP password.
/// @param settings Configuration to validate.
/// @param error First failed validation category.
/// @return true when all fields are valid.
[[nodiscard]] bool validateWifiSettings(const WifiSettings& settings,
                                        WifiValidationError& error) noexcept;

/// @brief Compare two Wi-Fi configurations without comparing padding bytes.
[[nodiscard]] bool equalWifiSettings(const WifiSettings& lhs, const WifiSettings& rhs) noexcept;

/// @brief Copy a bounded C string into a fixed-size field.
/// @return false when the source does not fit.
[[nodiscard]] bool copyWifiText(char* destination, size_t capacity, const char* source) noexcept;

/// @brief Number of bytes in the persisted Wi-Fi block.
constexpr size_t kWifiSettingsEncodedSize = 464;

/// @brief Encode a configuration with a header and CRC-32.
/// @return Encoded length, or zero on invalid input/capacity failure.
[[nodiscard]] size_t encodeWifiSettings(const WifiSettings& settings, uint8_t* out,
                                        size_t capacity) noexcept;

/// @brief Decode and validate a persisted Wi-Fi block.
[[nodiscard]] WifiDecodeStatus decodeWifiSettings(const uint8_t* data, size_t length,
                                                  WifiSettings& out) noexcept;

}  // namespace net
}  // namespace hydro