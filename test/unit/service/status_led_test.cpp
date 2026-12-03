#include "hydro/service/status_led.hpp"

#include "test_framework.h"

namespace {

using hydro::led::LedState;
using hydro::led::selectState;
using hydro::led::StatusLed;

}  // namespace

HYDRO_TEST(StatusLed, Select_normal_whenAllQuiet) {
  HYDRO_CHECK_EQ(static_cast<int>(selectState(false, false, true, false)),
                 static_cast<int>(LedState::kNormal));
}

HYDRO_TEST(StatusLed, Select_latchBeatsEverything) {
  HYDRO_CHECK_EQ(static_cast<int>(selectState(true, true, false, true)),
                 static_cast<int>(LedState::kLowLevelAlarm));
}

HYDRO_TEST(StatusLed, Select_i2cBeatsWifiAndOverflow) {
  HYDRO_CHECK_EQ(static_cast<int>(selectState(false, true, false, true)),
                 static_cast<int>(LedState::kCriticalI2c));
}

HYDRO_TEST(StatusLed, Select_wifiLostBeatsOverflow) {
  HYDRO_CHECK_EQ(static_cast<int>(selectState(false, false, false, true)),
                 static_cast<int>(LedState::kWifiLost));
}

HYDRO_TEST(StatusLed, Select_overflow_whenOnlyOverflow) {
  HYDRO_CHECK_EQ(static_cast<int>(selectState(false, false, true, true)),
                 static_cast<int>(LedState::kOverflow));
}

HYDRO_TEST(StatusLed, Normal_isSteadyOn) {
  StatusLed led;
  for (uint32_t now = 0; now < 5000; now += 137) {
    HYDRO_CHECK(led.update(now, LedState::kNormal));
  }
}

HYDRO_TEST(StatusLed, Latch_blinksEvery200ms) {
  StatusLed led;
  // Первые 100 мс горит, следующие 100 — нет.
  HYDRO_CHECK(led.update(0, LedState::kLowLevelAlarm));
  HYDRO_CHECK(led.update(99, LedState::kLowLevelAlarm));
  HYDRO_CHECK(!led.update(100, LedState::kLowLevelAlarm));
  HYDRO_CHECK(!led.update(199, LedState::kLowLevelAlarm));
  HYDRO_CHECK(led.update(200, LedState::kLowLevelAlarm));
}

HYDRO_TEST(StatusLed, WifiLost_blinksSlowly) {
  StatusLed led;
  HYDRO_CHECK(led.update(0, LedState::kWifiLost));
  HYDRO_CHECK(!led.update(200, LedState::kWifiLost));
  HYDRO_CHECK(!led.update(1500, LedState::kWifiLost));
  // Период 2000 мс: на 2000 снова горит.
  HYDRO_CHECK(led.update(2000, LedState::kWifiLost));
}

HYDRO_TEST(StatusLed, CriticalI2c_hasTwoFlashesPerPeriod) {
  StatusLed led;
  // 120 горения, 120 паузы, 120 горения, 1200 паузы — период 1560 мс.
  HYDRO_CHECK(led.update(0, LedState::kCriticalI2c));
  HYDRO_CHECK(!led.update(150, LedState::kCriticalI2c));
  HYDRO_CHECK(led.update(260, LedState::kCriticalI2c));
  HYDRO_CHECK(!led.update(400, LedState::kCriticalI2c));
  HYDRO_CHECK(led.update(1560, LedState::kCriticalI2c));
}

HYDRO_TEST(StatusLed, Overflow_hasThreeFlashesPerPeriod) {
  StatusLed led;
  // 120/120 трижды, затем 1500 паузы — период 2100 мс.
  HYDRO_CHECK(led.update(0, LedState::kOverflow));
  HYDRO_CHECK(led.update(260, LedState::kOverflow));
  HYDRO_CHECK(led.update(520, LedState::kOverflow));
  HYDRO_CHECK(!led.update(800, LedState::kOverflow));
  HYDRO_CHECK(!led.update(2099, LedState::kOverflow));
  HYDRO_CHECK(led.update(2100, LedState::kOverflow));
}

HYDRO_TEST(StatusLed, StateChange_restartsPattern) {
  StatusLed led;
  led.update(0, LedState::kNormal);
  // Смена состояния начинается с фазы «горит», а не с середины узора.
  HYDRO_CHECK(led.update(500, LedState::kLowLevelAlarm));
  HYDRO_CHECK(led.state() == LedState::kLowLevelAlarm);
  HYDRO_CHECK(!led.update(600, LedState::kLowLevelAlarm));
}

HYDRO_TEST(StatusLed, MillisOverflow_keepsPattern) {
  StatusLed led;
  const uint32_t start = 0xFFFFFF00u;
  HYDRO_CHECK(led.update(start, LedState::kLowLevelAlarm));
  HYDRO_CHECK(led.update(start + 99, LedState::kLowLevelAlarm));
  HYDRO_CHECK(!led.update(start + 100, LedState::kLowLevelAlarm));
}