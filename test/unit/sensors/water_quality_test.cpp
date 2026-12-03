#include "hydro/sensors/water_quality.hpp"

#include <cmath>

#include "test_framework.h"

namespace {

using hydro::sensors::calculatePpm500;
using hydro::sensors::convertPh;

HYDRO_TEST(WaterQuality, ConvertPh_validValue_isStoredInMilliPh) {
  int16_t value = 0;
  HYDRO_CHECK(convertPh(7.125f, value));
  HYDRO_CHECK_EQ(value, 7125);
}

HYDRO_TEST(WaterQuality, ConvertPh_acceptsBounds) {
  int16_t value = -1;
  HYDRO_CHECK(convertPh(0.0f, value));
  HYDRO_CHECK_EQ(value, 0);
  HYDRO_CHECK(convertPh(14.0f, value));
  HYDRO_CHECK_EQ(value, 14000);
}

HYDRO_TEST(WaterQuality, ConvertPh_rejectsInvalidValues) {
  int16_t value = 0;
  HYDRO_CHECK(!convertPh(-0.1f, value));
  HYDRO_CHECK(!convertPh(14.1f, value));
  HYDRO_CHECK(!convertPh(NAN, value));
}

HYDRO_TEST(WaterQuality, CalculatePpm500_usesScale500) {
  uint16_t ppm = 0;
  HYDRO_CHECK(calculatePpm500(2.5f, ppm));
  HYDRO_CHECK_EQ(ppm, 1250);
}

HYDRO_TEST(WaterQuality, CalculatePpm500_roundsAndAcceptsZero) {
  uint16_t ppm = 99;
  HYDRO_CHECK(calculatePpm500(0.0f, ppm));
  HYDRO_CHECK_EQ(ppm, 0);
  HYDRO_CHECK(calculatePpm500(0.001f, ppm));
  HYDRO_CHECK_EQ(ppm, 1);
}

HYDRO_TEST(WaterQuality, CalculatePpm500_rejectsInvalidValues) {
  uint16_t ppm = 0;
  HYDRO_CHECK(!calculatePpm500(-1.0f, ppm));
  HYDRO_CHECK(!calculatePpm500(INFINITY, ppm));
  HYDRO_CHECK(!calculatePpm500(200.0f, ppm));
}

}  // namespace