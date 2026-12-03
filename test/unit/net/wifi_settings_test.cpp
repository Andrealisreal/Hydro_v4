#include "hydro/net/wifi_settings.hpp"

#include <cstring>

#include "test_framework.h"

namespace {

hydro::net::WifiSettings validSettings() {
  hydro::net::WifiSettings settings{};
  hydro::net::setWifiDefaults(settings);
  hydro::net::copyWifiText(settings.profiles[0].ssid, sizeof(settings.profiles[0].ssid), "Home24");
  hydro::net::copyWifiText(settings.profiles[0].password, sizeof(settings.profiles[0].password),
                           "password1");
  settings.profile_count = 1;
  return settings;
}

}  // namespace

HYDRO_TEST(WifiSettings, Defaults_haveFactoryApPasswordAndNoProfiles) {
  hydro::net::WifiSettings settings{};
  hydro::net::setWifiDefaults(settings);
  HYDRO_CHECK_EQ(settings.profile_count, 0);
  HYDRO_CHECK_STREQ(settings.ap_password, "12345678");
}

HYDRO_TEST(WifiSettings, Validate_acceptsOneSecuredProfile) {
  const hydro::net::WifiSettings settings = validSettings();
  hydro::net::WifiValidationError error = hydro::net::WifiValidationError::kNone;
  HYDRO_CHECK(hydro::net::validateWifiSettings(settings, error));
  HYDRO_CHECK_EQ(static_cast<int>(error), static_cast<int>(hydro::net::WifiValidationError::kNone));
}

HYDRO_TEST(WifiSettings, Validate_rejectsShortApPassword) {
  hydro::net::WifiSettings settings = validSettings();
  std::strcpy(settings.ap_password, "short");
  hydro::net::WifiValidationError error = hydro::net::WifiValidationError::kNone;
  HYDRO_CHECK(!hydro::net::validateWifiSettings(settings, error));
  HYDRO_CHECK_EQ(static_cast<int>(error),
                 static_cast<int>(hydro::net::WifiValidationError::kApPassword));
}

HYDRO_TEST(WifiSettings, Validate_rejectsDuplicateSsids) {
  hydro::net::WifiSettings settings = validSettings();
  settings.profile_count = 2;
  settings.profiles[1] = settings.profiles[0];
  hydro::net::WifiValidationError error = hydro::net::WifiValidationError::kNone;
  HYDRO_CHECK(!hydro::net::validateWifiSettings(settings, error));
  HYDRO_CHECK_EQ(static_cast<int>(error),
                 static_cast<int>(hydro::net::WifiValidationError::kDuplicateSsid));
}

HYDRO_TEST(WifiSettings, EncodeDecode_roundTripPreservesValues) {
  const hydro::net::WifiSettings original = validSettings();
  uint8_t encoded[hydro::net::kWifiSettingsEncodedSize] = {};
  HYDRO_CHECK_EQ(hydro::net::encodeWifiSettings(original, encoded, sizeof(encoded)),
                 sizeof(encoded));
  hydro::net::WifiSettings decoded{};
  HYDRO_CHECK_EQ(hydro::net::decodeWifiSettings(encoded, sizeof(encoded), decoded),
                 hydro::net::WifiDecodeStatus::kOk);
  HYDRO_CHECK(hydro::net::equalWifiSettings(original, decoded));
}

HYDRO_TEST(WifiSettings, Decode_rejectsCorruptedCrc) {
  const hydro::net::WifiSettings original = validSettings();
  uint8_t encoded[hydro::net::kWifiSettingsEncodedSize] = {};
  hydro::net::encodeWifiSettings(original, encoded, sizeof(encoded));
  encoded[10] ^= 0x40;
  hydro::net::WifiSettings decoded{};
  HYDRO_CHECK_EQ(hydro::net::decodeWifiSettings(encoded, sizeof(encoded), decoded),
                 hydro::net::WifiDecodeStatus::kBadCrc);
}

HYDRO_TEST(WifiSettings, Validate_acceptsOpenProfile) {
  hydro::net::WifiSettings settings = validSettings();
  settings.profiles[0].password[0] = '\0';
  hydro::net::WifiValidationError error = hydro::net::WifiValidationError::kNone;
  HYDRO_CHECK(hydro::net::validateWifiSettings(settings, error));
}