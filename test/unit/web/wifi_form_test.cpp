#include "hydro/web/wifi_form.hpp"

#include <cstring>
#include <string>

#include "test_framework.h"

namespace {

std::string validBody() {
  return "ssid0=Home24\n"
         "password0=password1\n"
         "ssid1=Backup24\n"
         "password1=password2\n"
         "ssid2=\n"
         "password2=\n"
         "ssid3=\n"
         "password3=\n"
         "ap_password=newpassword\n"
         "ap_password_confirm=newpassword\n";
}

hydro::net::WifiSettings currentSettings() {
  hydro::net::WifiSettings current{};
  hydro::net::setWifiDefaults(current);
  hydro::net::copyWifiText(current.profiles[0].ssid, sizeof(current.profiles[0].ssid), "Home24");
  hydro::net::copyWifiText(current.profiles[0].password, sizeof(current.profiles[0].password),
                           "oldpass1");
  current.profile_count = 1;
  return current;
}

}  // namespace

HYDRO_TEST(WifiForm, Parse_acceptsCompleteBody) {
  hydro::web::WifiSettingsForm form{};
  const char* failed = nullptr;
  const std::string body = validBody();
  HYDRO_CHECK(hydro::web::parseWifiForm(body.c_str(), body.size(), form, failed));
  HYDRO_CHECK_STREQ(form.ssids[0], "Home24");
  HYDRO_CHECK_STREQ(form.ap_password, "newpassword");
}

HYDRO_TEST(WifiForm, Parse_rejectsMissingField) {
  hydro::web::WifiSettingsForm form{};
  const char* failed = nullptr;
  const std::string body = "ssid0=Home24\n";
  HYDRO_CHECK(!hydro::web::parseWifiForm(body.c_str(), body.size(), form, failed));
  HYDRO_CHECK(failed != nullptr);
}

HYDRO_TEST(WifiForm, Apply_emptyExistingPassword_keepsStoredSecret) {
  hydro::web::WifiSettingsForm form{};
  const char* failed = nullptr;
  const std::string body =
      "ssid0=Home24\npassword0=\nssid1=\npassword1=\nssid2=\npassword2=\n"
      "ssid3=\npassword3=\nap_password=newpassword\n"
      "ap_password_confirm=newpassword\n";
  HYDRO_CHECK(hydro::web::parseWifiForm(body.c_str(), body.size(), form, failed));
  hydro::net::WifiSettings result{};
  hydro::net::WifiValidationError error = hydro::net::WifiValidationError::kNone;
  HYDRO_CHECK(hydro::web::applyWifiForm(form, currentSettings(), result, error));
  HYDRO_CHECK_STREQ(result.profiles[0].password, "oldpass1");
  HYDRO_CHECK_STREQ(result.ap_password, "newpassword");
}

HYDRO_TEST(WifiForm, Apply_newApPassword_requiresMatchingConfirmation) {
  hydro::web::WifiSettingsForm form{};
  std::strcpy(form.ssids[0], "Home24");
  std::strcpy(form.passwords[0], "password1");
  std::strcpy(form.ap_password, "newpassword");
  std::strcpy(form.ap_password_confirm, "different");
  hydro::net::WifiSettings result{};
  hydro::net::WifiValidationError error = hydro::net::WifiValidationError::kNone;
  HYDRO_CHECK(!hydro::web::applyWifiForm(form, currentSettings(), result, error));
  HYDRO_CHECK_EQ(static_cast<int>(error),
                 static_cast<int>(hydro::net::WifiValidationError::kApPassword));
}

HYDRO_TEST(WifiForm, Apply_newOpenNetwork_allowsEmptyWifiPassword) {
  hydro::web::WifiSettingsForm form{};
  std::strcpy(form.ssids[0], "Open24");
  std::strcpy(form.ap_password, "newpassword");
  std::strcpy(form.ap_password_confirm, "newpassword");
  hydro::net::WifiSettings result{};
  hydro::net::WifiValidationError error = hydro::net::WifiValidationError::kNone;
  HYDRO_CHECK(hydro::web::applyWifiForm(form, currentSettings(), result, error));
  HYDRO_CHECK_STREQ(result.profiles[0].ssid, "Open24");
  HYDRO_CHECK_EQ(result.profiles[0].password[0], '\0');
}