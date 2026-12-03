#include "hydro/core/firmware_version.hpp"

#include <cstring>

#include "test_framework.h"

namespace {

HYDRO_TEST(FirmwareVersion, isNotEmpty) {
  HYDRO_CHECK(std::strlen(hydro::kFirmwareVersion) > 0);
}

HYDRO_TEST(FirmwareVersion, currentReleaseIs021) {
  HYDRO_CHECK_EQ(std::strcmp(hydro::kFirmwareVersion, "0.2.1"), 0);
}

HYDRO_TEST(FirmwareVersion, webVersionIsNotEmpty) {
  HYDRO_CHECK(std::strlen(hydro::kWebVersion) > 0);
}

HYDRO_TEST(FirmwareVersion, hasMajorMinorPatchFormat) {
  const char* version = hydro::kFirmwareVersion;
  int dots = 0;
  for (const char* p = version; *p != '\0'; ++p) {
    if (*p == '.') {
      ++dots;
    } else if (*p < '0' || *p > '9') {
      HYDRO_CHECK(false);
    }
  }
  HYDRO_CHECK_EQ(dots, 2);
}

HYDRO_TEST(FirmwareVersion, webVersionHasMajorMinorPatchFormat) {
  const char* version = hydro::kWebVersion;
  int dots = 0;
  for (const char* p = version; *p != '\0'; ++p) {
    if (*p == '.') {
      ++dots;
    } else if (*p < '0' || *p > '9') {
      HYDRO_CHECK(false);
    }
  }
  HYDRO_CHECK_EQ(dots, 2);
}

HYDRO_TEST(FirmwareVersion, buildDateIsNotEmpty) {
  HYDRO_CHECK(std::strlen(hydro::kFirmwareBuildDate) > 0);
}

}  // namespace