#include "hydro/time/date_time.hpp"
#include "test_framework.h"

namespace {

using hydro::time::DateTime;
using hydro::time::daysBetween;

/// @brief Дата без времени.
DateTime date(uint16_t year, uint8_t month, uint8_t day) {
  DateTime value;
  value.year = year;
  value.month = month;
  value.day = day;
  value.hour = 0;
  value.minute = 0;
  value.second = 0;
  return value;
}

/// @brief Одна и та же дата даёт ноль суток.
HYDRO_TEST(DaysBetweenTests, sameDate_zero) {
  HYDRO_CHECK_EQ(daysBetween(date(2026, 1, 5), date(2026, 1, 5)), 0);
}

/// @brief Соседние сутки дают единицу.
HYDRO_TEST(DaysBetweenTests, nextDay_one) {
  HYDRO_CHECK_EQ(daysBetween(date(2026, 1, 5), date(2026, 1, 6)), 1);
}

/// @brief Переход через границу месяца.
HYDRO_TEST(DaysBetweenTests, monthBoundary) {
  HYDRO_CHECK_EQ(daysBetween(date(2026, 1, 31), date(2026, 2, 1)), 1);
}

/// @brief Переход через границу года.
HYDRO_TEST(DaysBetweenTests, yearBoundary) {
  HYDRO_CHECK_EQ(daysBetween(date(2025, 12, 31), date(2026, 1, 1)), 1);
}

/// @brief Високосный февраль короче на сутки: 29 февраля существует.
HYDRO_TEST(DaysBetweenTests, leapFebruary) {
  HYDRO_CHECK_EQ(daysBetween(date(2024, 2, 28), date(2024, 3, 1)), 2);
  HYDRO_CHECK_EQ(daysBetween(date(2026, 2, 28), date(2026, 3, 1)), 1);
}

/// @brief Обратный порядок даёт отрицательное значение.
HYDRO_TEST(DaysBetweenTests, reversed_isNegative) {
  HYDRO_CHECK_EQ(daysBetween(date(2026, 1, 6), date(2026, 1, 5)), -1);
}

/// @brief Год целиком: 2026 не високосный, 366 суток.
HYDRO_TEST(DaysBetweenTests, wholeYear) {
  HYDRO_CHECK_EQ(daysBetween(date(2026, 1, 1), date(2027, 1, 1)), 365);
  HYDRO_CHECK_EQ(daysBetween(date(2024, 1, 1), date(2025, 1, 1)), 366);
}

/// @brief Недопустимая дата даёт ноль, а не мусор.
HYDRO_TEST(DaysBetweenTests, invalidDate_returnsZero) {
  HYDRO_CHECK_EQ(daysBetween(date(2026, 13, 1), date(2026, 1, 1)), 0);
}

}  // namespace