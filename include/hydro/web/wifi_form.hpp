#pragma once

#include <cstddef>

#include "hydro/net/wifi_settings.hpp"

namespace hydro {
namespace web {

/// @brief Untrusted network form as submitted by a browser.
struct WifiSettingsForm {
  char ssids[net::kWifiMaxProfiles][net::kWifiSsidLength];
  char passwords[net::kWifiMaxProfiles][net::kWifiPasswordLength];
  char ap_password[net::kWifiPasswordLength];
  char ap_password_confirm[net::kWifiPasswordLength];
};

/// @brief Parse a complete Wi-Fi form without exposing secrets in the result page.
[[nodiscard]] bool parseWifiForm(const char* body, size_t length, WifiSettingsForm& out,
                                 const char*& failed_message) noexcept;

/// @brief Validate the request and merge omitted profile passwords with current settings.
[[nodiscard]] bool applyWifiForm(const WifiSettingsForm& form, const net::WifiSettings& current,
                                 net::WifiSettings& out, net::WifiValidationError& error) noexcept;

/// @brief Localized validation error; never includes submitted values.
[[nodiscard]] const char* wifiValidationMessage(net::WifiValidationError error) noexcept;

}  // namespace web
}  // namespace hydro