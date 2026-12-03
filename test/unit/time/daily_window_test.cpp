#include "hydro/time/daily_window.hpp"

#include "test_framework.h"

namespace {

using hydro::time::crossesMidnight;
using hydro::time::DailyWindow;
using hydro::time::isInside;
using hydro::time::isWindowValid;
using hydro::time::minuteOfDay;

/// @brief Минуты от полуночи считаются как часы * 60 + минуты.
HYDRO_TEST(DailyWindowTests, minuteOfDay_converts) {
  HYDRO_CHECK_EQ(minuteOfDay(0, 0), 0);
  HYDRO_CHECK_EQ(minuteOfDay(6, 30), 390);
  HYDRO_CHECK_EQ(minuteOfDay(23, 59), 1439);
}

/// @brief Окно вне суток недопустимо.
HYDRO_TEST(DailyWindowTests, validWindow_bounds) {
  DailyWindow window = {0, 1439};
  HYDRO_CHECK(isWindowValid(window));
  window.end_minute = 1440;
  HYDRO_CHECK(!isWindowValid(window));
}

/// @brief Окно пересекает полночь, когда конец раньше начала.
HYDRO_TEST(DailyWindowTests, crossesMidnight_detected) {
  HYDRO_CHECK(!crossesMidnight(DailyWindow{360, 1320}));
  HYDRO_CHECK(crossesMidnight(DailyWindow{1320, 360}));
}

/// @brief Обычное окно: начало включается, конец исключается.
HYDRO_TEST(DailyWindowTests, normalWindow_boundaries) {
  const DailyWindow day = {360, 1320};  // 06:00–22:00
  HYDRO_CHECK(!isInside(day, 359));
  HYDRO_CHECK(isInside(day, 360));
  HYDRO_CHECK(isInside(day, 1000));
  HYDRO_CHECK(!isInside(day, 1320));
  HYDRO_CHECK(!isInside(day, 0));
}

/// @brief Окно через полночь охватывает вечер и раннее утро.
HYDRO_TEST(DailyWindowTests, midnightCrossingWindow_boundaries) {
  const DailyWindow night = {1320, 360};  // 22:00–06:00
  HYDRO_CHECK(!isInside(night, 1319));
  HYDRO_CHECK(isInside(night, 1320));
  HYDRO_CHECK(isInside(night, 1439));
  HYDRO_CHECK(isInside(night, 0));
  HYDRO_CHECK(isInside(night, 359));
  HYDRO_CHECK(!isInside(night, 360));
  HYDRO_CHECK(!isInside(night, 720));
}

/// @brief Совпадающие границы означают круглосуточное окно.
HYDRO_TEST(DailyWindowTests, equalBounds_meansWholeDay) {
  const DailyWindow always = {600, 600};
  HYDRO_CHECK(isInside(always, 0));
  HYDRO_CHECK(isInside(always, 600));
  HYDRO_CHECK(isInside(always, 1439));
}

/// @brief Значение вне суток не попадает ни в какое окно.
HYDRO_TEST(DailyWindowTests, outOfRangeMinute_isOutside) {
  const DailyWindow always = {0, 0};
  HYDRO_CHECK(!isInside(always, 1440));
}

}  // namespace