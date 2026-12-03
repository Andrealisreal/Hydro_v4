#include "../../../src/net/mqtt_root_ca.hpp"

#include <algorithm>
#include <cstddef>
#include <cstring>

#include "test_framework.h"

namespace {

const char* base64Body() {
  const char* begin = std::strstr(hydro::net::kMqttRootCa, "-----BEGIN CERTIFICATE-----\n");
  if (begin == nullptr) {
    return nullptr;
  }
  return begin + std::strlen("-----BEGIN CERTIFICATE-----\n");
}

size_t base64Length() {
  const char* body = base64Body();
  const char* end = body == nullptr ? nullptr : std::strstr(body, "\n-----END CERTIFICATE-----");
  if (body == nullptr || end == nullptr) {
    return 0U;
  }
  return static_cast<size_t>(end - body) - static_cast<size_t>(std::count(body, end, '\n'));
}

}  // namespace

HYDRO_TEST(MqttRootCa, EmbeddedCertificate_hasPemMarkersAndExpectedBase64Length) {
  HYDRO_CHECK(std::strstr(hydro::net::kMqttRootCa, "-----BEGIN CERTIFICATE-----\n") != nullptr);
  HYDRO_CHECK(std::strstr(hydro::net::kMqttRootCa, "\n-----END CERTIFICATE-----\n") != nullptr);
  HYDRO_CHECK_EQ(base64Length(), 1856U);
}

HYDRO_TEST(MqttRootCa, EmbeddedCertificate_containsOfficialIsrgRootX1Fragment) {
  HYDRO_CHECK(std::strstr(hydro::net::kMqttRootCa,
                          "NFtY2PwByVS5uCbMiogziUwthDyC3+6WVwW6LLv3xLfHTju") != nullptr);
}