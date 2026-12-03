#pragma once

#include <Preferences.h>

#include "hydro/net/wifi_settings.hpp"

namespace hydro {
namespace io {

/// @brief Result of reading the persisted Wi-Fi configuration.
enum class WifiStoreReadStatus : uint8_t {
  kOk = 0,
  kNotFound,
  kError,
};

/// @brief NVS adapter for station profiles and the provisioning AP password.
class PreferencesWifiSettingsStore final {
public:
  explicit PreferencesWifiSettingsStore(const char* name_space = "hydro_wifi") noexcept;

  /// @brief Open the NVS namespace.
  bool begin(bool read_only = false);

  /// @brief Read and decode the complete Wi-Fi block.
  WifiStoreReadStatus read(net::WifiSettings& out);

  /// @brief Encode and write the complete Wi-Fi block.
  bool write(const net::WifiSettings& settings);

  /// @brief Remove the complete Wi-Fi block.
  bool erase();

  [[nodiscard]] bool isOpen() const noexcept { return _opened; }

private:
  Preferences _prefs;
  const char* _namespace_name;
  bool _opened;
};

}  // namespace io
}  // namespace hydro