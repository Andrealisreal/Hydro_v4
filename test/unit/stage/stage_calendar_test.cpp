#include "hydro/stage/stage_calendar.hpp"

#include "test_framework.h"

namespace {

using hydro::stage::selectStage;
using hydro::stage::StageConfig;
using hydro::stage::StageInfo;
using hydro::stage::StageSource;
using hydro::time::DateTime;

/// @brief Конфигурация календаря: начало 2026-01-01, стадии 10 и 20 дней.
StageConfig calendarConfig() {
  StageConfig config;
  config.source = StageSource::kCalendar;
  config.manual_stage = 0;
  config.stage1_days = 10;
  config.stage2_days = 20;
  config.start_year = 2026;
  config.start_month = 1;
  config.start_day = 1;
  return config;
}

/// @brief Дата и время без секунд.
DateTime date(uint16_t year, uint8_t month, uint8_t day) {
  DateTime value;
  value.year = year;
  value.month = month;
  value.day = day;
  value.hour = 12;
  value.minute = 0;
  value.second = 0;
  return value;
}

/// @brief Ручной режим возвращает заданную стадию и не зависит от даты.
HYDRO_TEST(StageTests, manual_returnsConfiguredStage) {
  StageConfig config = calendarConfig();
  config.source = StageSource::kManual;
  config.manual_stage = 2;

  const StageInfo info = selectStage(config, date(2026, 5, 5));
  HYDRO_CHECK_EQ(info.index, 2);
  HYDRO_CHECK(!info.calendar_used);
  HYDRO_CHECK_EQ(info.day_number, 0);
}

/// @brief Некорректный номер ручной стадии приводится к первой.
HYDRO_TEST(StageTests, manual_outOfRange_fallsBackToFirst) {
  StageConfig config = calendarConfig();
  config.source = StageSource::kManual;
  config.manual_stage = 7;

  const StageInfo info = selectStage(config, date(2026, 5, 5));
  HYDRO_CHECK_EQ(info.index, 0);
}

/// @brief В день начала идёт первая стадия, первый день.
HYDRO_TEST(StageTests, calendar_firstDay_isStageOne) {
  const StageInfo info = selectStage(calendarConfig(), date(2026, 1, 1));
  HYDRO_CHECK_EQ(info.index, 0);
  HYDRO_CHECK_EQ(info.day_number, 1);
  HYDRO_CHECK_EQ(info.stage_day, 1);
  HYDRO_CHECK(info.calendar_valid);
}

/// @brief Последний день стадии 1 остаётся первой стадией.
HYDRO_TEST(StageTests, calendar_stageOneBoundary) {
  const StageInfo info = selectStage(calendarConfig(), date(2026, 1, 10));
  HYDRO_CHECK_EQ(info.index, 0);
  HYDRO_CHECK_EQ(info.day_number, 10);
  HYDRO_CHECK_EQ(info.stage_day, 10);
}

/// @brief Следующий день переводит на стадию 2 с первого дня.
HYDRO_TEST(StageTests, calendar_stageTwoStartsNextDay) {
  const StageInfo info = selectStage(calendarConfig(), date(2026, 1, 11));
  HYDRO_CHECK_EQ(info.index, 1);
  HYDRO_CHECK_EQ(info.day_number, 11);
  HYDRO_CHECK_EQ(info.stage_day, 1);
}

/// @brief Третья стадия начинается после суммы первых двух.
HYDRO_TEST(StageTests, calendar_stageThreeStartsAfterTwo) {
  const StageInfo info = selectStage(calendarConfig(), date(2026, 1, 31));
  HYDRO_CHECK_EQ(info.index, 2);
  HYDRO_CHECK_EQ(info.day_number, 31);
  HYDRO_CHECK_EQ(info.stage_day, 1);
}

/// @brief Переход через границу месяца считается по календарю.
HYDRO_TEST(StageTests, calendar_crossesMonthBoundary) {
  StageConfig config = calendarConfig();
  config.start_year = 2026;
  config.start_month = 2;
  config.start_day = 25;

  // 2026-02-25 — день 1, 2026-03-01 — день 5.
  const StageInfo info = selectStage(config, date(2026, 3, 1));
  HYDRO_CHECK_EQ(info.day_number, 5);
  HYDRO_CHECK_EQ(info.index, 0);
}

/// @brief Дата начала в будущем — календарь непригоден.
HYDRO_TEST(StageTests, calendar_futureStart_invalid) {
  const StageInfo info = selectStage(calendarConfig(), date(2025, 12, 31));
  HYDRO_CHECK(!info.calendar_valid);
  HYDRO_CHECK_EQ(info.index, 0);
  HYDRO_CHECK_EQ(info.day_number, 0);
}

/// @brief Некорректная дата начала — календарь непригоден.
HYDRO_TEST(StageTests, calendar_invalidStartDate_invalid) {
  StageConfig config = calendarConfig();
  config.start_month = 13;

  const StageInfo info = selectStage(config, date(2026, 5, 5));
  HYDRO_CHECK(!info.calendar_valid);
  HYDRO_CHECK_EQ(info.index, 0);
}

/// @brief Нулевые длительности стадий сразу переводят на стадию 3.
HYDRO_TEST(StageTests, calendar_zeroDurations_jumpToThird) {
  StageConfig config = calendarConfig();
  config.stage1_days = 0;
  config.stage2_days = 0;

  const StageInfo info = selectStage(config, date(2026, 1, 1));
  HYDRO_CHECK_EQ(info.index, 2);
  HYDRO_CHECK_EQ(info.stage_day, 1);
}

}  // namespace