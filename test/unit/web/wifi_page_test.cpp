#include "hydro/web/wifi_page.hpp"

#include <cstdio>
#include <cstring>

#include "test_framework.h"

namespace {

bool contains(const char* text, const char* fragment) {
  return std::strstr(text, fragment) != nullptr;
}

hydro::web::StatusSnapshot snapshot() {
  hydro::web::StatusSnapshot value{};
  std::snprintf(value.ip, sizeof(value.ip), "192.168.4.1");
  value.wifi_provisioning = true;
  std::snprintf(value.wifi_ap_ssid, sizeof(value.wifi_ap_ssid), "Hydro-A1B2C3");
  std::snprintf(value.wifi_profile_ssids[0], sizeof(value.wifi_profile_ssids[0]), "Home\"<24");
  return value;
}

}  // namespace

HYDRO_TEST(WifiPage, Format_showsProfilesAndProvisioningAddress) {
  char buffer[hydro::web::kWifiPageCapacity] = {};
  size_t length = 0;
  HYDRO_CHECK(
      hydro::web::formatWifiPage(snapshot(), nullptr, true, buffer, sizeof(buffer), length));
  HYDRO_CHECK(contains(buffer, "action=\"/api/wifi\""));
  HYDRO_CHECK(contains(buffer, "name=\"ssid0\""));
  HYDRO_CHECK(contains(buffer, "Hydro-A1B2C3"));
  HYDRO_CHECK(contains(buffer, "Home&quot;&lt;24"));
  HYDRO_CHECK(contains(buffer, "12345678"));
}

HYDRO_TEST(WifiPage, Format_neverRendersSubmittedPasswords) {
  char buffer[hydro::web::kWifiPageCapacity] = {};
  size_t length = 0;
  HYDRO_CHECK(
      hydro::web::formatWifiPage(snapshot(), nullptr, true, buffer, sizeof(buffer), length));
  HYDRO_CHECK(!contains(buffer, "value=\"password1\""));
  HYDRO_CHECK(!contains(buffer, "value=\"newpassword\""));
  HYDRO_CHECK(!contains(buffer, "value=\"Home\"<24\""));
}