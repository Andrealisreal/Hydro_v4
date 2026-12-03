#include "hydro/light/light_logic.hpp"

#include "test_framework.h"

namespace {

using hydro::light::lightState;
using hydro::relays::LoadState;
using hydro::time::DailyWindow;

/// @brief Внутри окна свет включён.
HYDRO_TEST(LightTests, insideWindow_isOn) {
  const DailyWindow schedule = {360, 1320};  // 06:00–22:00
  HYDRO_CHECK(lightState(schedule, 720) == LoadState::kOn);
}

/// @brief До начала окна свет выключен.
HYDRO_TEST(LightTests, beforeWindow_isOff) {
  const DailyWindow schedule = {360, 1320};
  HYDRO_CHECK(lightState(schedule, 359) == LoadState::kOff);
}

/// @brief В момент выключения свет уже выключен: конец исключается.
HYDRO_TEST(LightTests, atEnd_isOff) {
  const DailyWindow schedule = {360, 1320};
  HYDRO_CHECK(lightState(schedule, 1320) == LoadState::kOff);
}

/// @brief Окно через полночь горит вечером и утром.
HYDRO_TEST(LightTests, midnightCrossing_bothSides) {
  const DailyWindow schedule = {1320, 360};  // 22:00–06:00
  HYDRO_CHECK(lightState(schedule, 1380) == LoadState::kOn);
  HYDRO_CHECK(lightState(schedule, 120) == LoadState::kOn);
  HYDRO_CHECK(lightState(schedule, 720) == LoadState::kOff);
}

}  // namespace