#include "hydro/time/date_time.hpp"

#include "test_framework.h"

namespace {

using hydro::time::addMinutes;
using hydro::time::compare;
using hydro::time::DateTime;
using hydro::time::daysInMonth;
using hydro::time::isLeapYear;
using hydro::time::isValid;
using hydro::time::weekdayIso;

/// @brief Допустимые значения принимаются и не меняются при сдвиге на ноль.
HYDRO_TEST(DateTime, addZeroMinutes_keepsValue) {
  const DateTime value = {2026, 11, 20, 12, 30, 0};
  const DateTime shifted = addMinutes(value, 0);
  HYDRO_CHECK_EQ(compare(shifted, value), 0);
}

/// @brief Переход через полночь вперёд.
HYDRO_TEST(DateTime, addMinutes_acrossMidnight) {
  const DateTime value = {2026, 11, 20, 23, 59, 0};
  const DateTime shifted = addMinutes(value, 2);
  HYDRO_CHECK_EQ(shifted.day, 21);
  HYDRO_CHECK_EQ(shifted.hour, 0);
  HYDRO_CHECK_EQ(shifted.minute, 1);
}

/// @brief Переход через полночь назад.
HYDRO_TEST(DateTime, addNegativeMinutes_acrossMidnight) {
  const DateTime value = {2026, 11, 20, 0, 0, 0};
  const DateTime shifted = addMinutes(value, -30);
  HYDRO_CHECK_EQ(shifted.day, 19);
  HYDRO_CHECK_EQ(shifted.hour, 23);
  HYDRO_CHECK_EQ(shifted.minute, 30);
}

/// @brief Переход через границу месяца назад (високосный год).
HYDRO_TEST(DateTime, addNegativeMinutes_acrossLeapDay) {
  const DateTime value = {2024, 3, 1, 0, 30, 0};
  const DateTime shifted = addMinutes(value, -60);
  HYDRO_CHECK_EQ(shifted.month, 2);
  HYDRO_CHECK_EQ(shifted.day, 29);
  HYDRO_CHECK_EQ(shifted.hour, 23);
  HYDRO_CHECK_EQ(shifted.minute, 30);
}

/// @brief Переход через границу года назад.
HYDRO_TEST(DateTime, addNegativeMinutes_acrossNewYear) {
  const DateTime value = {2026, 1, 1, 0, 30, 0};
  const DateTime shifted = addMinutes(value, -60);
  HYDRO_CHECK_EQ(shifted.year, 2025);
  HYDRO_CHECK_EQ(shifted.month, 12);
  HYDRO_CHECK_EQ(shifted.day, 31);
  HYDRO_CHECK_EQ(shifted.hour, 23);
  HYDRO_CHECK_EQ(shifted.minute, 30);
}

/// @brief Переход через границу года вперёд.
HYDRO_TEST(DateTime, addMinutes_acrossNewYearForward) {
  const DateTime value = {2026, 12, 31, 23, 59, 0};
  const DateTime shifted = addMinutes(value, 2);
  HYDRO_CHECK_EQ(shifted.year, 2027);
  HYDRO_CHECK_EQ(shifted.month, 1);
  HYDRO_CHECK_EQ(shifted.day, 1);
  HYDRO_CHECK_EQ(shifted.hour, 0);
  HYDRO_CHECK_EQ(shifted.minute, 1);
}

/// @brief Секунды при сдвиге сохраняются.
HYDRO_TEST(DateTime, addMinutes_keepsSeconds) {
  const DateTime value = {2026, 11, 20, 10, 0, 45};
  const DateTime shifted = addMinutes(value, 90);
  HYDRO_CHECK_EQ(shifted.hour, 11);
  HYDRO_CHECK_EQ(shifted.minute, 30);
  HYDRO_CHECK_EQ(shifted.second, 45);
}

/// @brief Большой сдвиг вперёд переносится по месяцам.
HYDRO_TEST(DateTime, addMinutes_largeShiftForward) {
  const DateTime value = {2026, 1, 30, 12, 0, 0};
  const DateTime shifted = addMinutes(value, 3 * 24 * 60);
  HYDRO_CHECK_EQ(shifted.month, 2);
  HYDRO_CHECK_EQ(shifted.day, 2);
}

/// @brief Недопустимый исход не портится сдвигом.
HYDRO_TEST(DateTime, addMinutes_invalidInput_unchanged) {
  const DateTime value = {2000, 1, 1, 0, 0, 0};  // раньше минимального года
  const DateTime shifted = addMinutes(value, 60);
  HYDRO_CHECK_EQ(compare(shifted, value), 0);
}

/// @brief Високосные годы по правилу Григорианского календаря.
HYDRO_TEST(DateTime, isLeapYear_knownValues) {
  HYDRO_CHECK(isLeapYear(2024));
  HYDRO_CHECK(!isLeapYear(2025));
  HYDRO_CHECK(!isLeapYear(2100));  // делится на 100, но не на 400
  HYDRO_CHECK(isLeapYear(2000));   // делится на 400
}

/// @brief Число дней в месяце с учётом високосного февраля.
HYDRO_TEST(DateTime, daysInMonth_knownValues) {
  HYDRO_CHECK_EQ(daysInMonth(2026, 1), 31);
  HYDRO_CHECK_EQ(daysInMonth(2026, 4), 30);
  HYDRO_CHECK_EQ(daysInMonth(2026, 2), 28);
  HYDRO_CHECK_EQ(daysInMonth(2024, 2), 29);
  HYDRO_CHECK_EQ(daysInMonth(2026, 13), 0);  // несуществующий месяц
}

/// @brief Проверка календарной даты.
HYDRO_TEST(DateTime, isValid_knownValues) {
  HYDRO_CHECK(isValid(DateTime{2026, 11, 20, 12, 30, 0}));
  HYDRO_CHECK(!isValid(DateTime{2026, 2, 29, 12, 0, 0}));  // не високосный
  HYDRO_CHECK(isValid(DateTime{2024, 2, 29, 12, 0, 0}));
  HYDRO_CHECK(!isValid(DateTime{2026, 11, 20, 24, 0, 0}));  // час 24
  HYDRO_CHECK(!isValid(DateTime{2026, 0, 1, 0, 0, 0}));     // месяц 0
  HYDRO_CHECK(!isValid(DateTime{2023, 1, 1, 0, 0, 0}));     // раньше минимума
}

/// @brief День недели по ISO для известных дат.
HYDRO_TEST(DateTime, weekdayIso_knownDates) {
  // 2024-01-01 — понедельник (1), 2026-11-20 — пятница (5).
  HYDRO_CHECK_EQ(weekdayIso(DateTime{2024, 1, 1, 0, 0, 0}), 1);
  HYDRO_CHECK_EQ(weekdayIso(DateTime{2026, 11, 20, 12, 0, 0}), 5);
  HYDRO_CHECK_EQ(weekdayIso(DateTime{2025, 1, 1, 0, 0, 0}), 3);  // среда
}

/// @brief День недели для недопустимой даты — 0.
HYDRO_TEST(DateTime, weekdayIso_invalidDate_returnsZero) {
  HYDRO_CHECK_EQ(weekdayIso(DateTime{2000, 1, 1, 0, 0, 0}), 0);
}

/// @brief Сравнение моментов.
HYDRO_TEST(DateTime, compare_ordersMoments) {
  const DateTime early = {2026, 11, 20, 12, 0, 0};
  const DateTime late = {2026, 11, 20, 12, 0, 1};
  HYDRO_CHECK_EQ(compare(early, late), -1);
  HYDRO_CHECK_EQ(compare(late, early), 1);
  HYDRO_CHECK_EQ(compare(early, early), 0);
}

}  // namespace

/// @brief Начало отсчёта времени журнала — 2000-01-01.
HYDRO_TEST(DateTimeEpoch, toEpoch_knownMoment) {
  const DateTime value = {2026, 11, 21, 18, 4, 12};
  HYDRO_CHECK_EQ(hydro::time::toEpochSeconds(value), 848599452u);
}

/// @brief Обратный перевод возвращает тот же момент.
HYDRO_TEST(DateTimeEpoch, roundTrip_keepsValue) {
  const DateTime value = {2026, 11, 21, 18, 4, 12};
  DateTime restored{};
  HYDRO_CHECK(hydro::time::fromEpochSeconds(hydro::time::toEpochSeconds(value), restored));
  HYDRO_CHECK_EQ(compare(restored, value), 0);
}

/// @brief Високосный день переводится без сдвига на сутки.
HYDRO_TEST(DateTimeEpoch, leapDay_roundTrip) {
  const DateTime value = {2028, 2, 29, 0, 0, 0};
  DateTime restored{};
  HYDRO_CHECK(hydro::time::fromEpochSeconds(hydro::time::toEpochSeconds(value), restored));
  HYDRO_CHECK_EQ(restored.day, 29);
  HYDRO_CHECK_EQ(restored.month, 2);
}

/// @brief Разница моментов в секундах: скачок на месяцы виден сразу.
HYDRO_TEST(DateTimeEpoch, secondsBetween_detectsJump) {
  const DateTime before = {2026, 11, 21, 18, 50, 17};
  const DateTime after = {2026, 4, 21, 18, 50, 30};
  const int32_t step = hydro::time::secondsBetween(before, after);
  HYDRO_CHECK(step < -1000000);
  HYDRO_CHECK_EQ(hydro::time::secondsBetween(before, before), 0);
}

/// @brief Недопустимый момент не превращается в «валидную» отметку.
HYDRO_TEST(DateTimeEpoch, invalidMoment_isZero) {
  const DateTime broken = {2000, 1, 1, 0, 0, 0};  // год ниже допустимого
  HYDRO_CHECK_EQ(hydro::time::toEpochSeconds(broken), 0u);
}

/// @brief Мусорные секунды не превращаются в дату.
HYDRO_TEST(DateTimeEpoch, fromEpoch_garbageRejected) {
  DateTime restored{};
  HYDRO_CHECK(!hydro::time::fromEpochSeconds(0xFFFFFFFFu, restored));
}
