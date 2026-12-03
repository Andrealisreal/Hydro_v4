#include "hydro/stage/stage_calendar.hpp"

namespace hydro {
namespace stage {

namespace {

/// @brief Стадия с неизвестным календарём.
StageInfo fallbackStage(uint8_t index) noexcept {
  StageInfo info;
  info.index = index < 3 ? index : 0;
  info.day_number = 0;
  info.stage_day = 0;
  info.calendar_used = false;
  info.calendar_valid = false;
  return info;
}

}  // namespace

StageInfo selectStage(const StageConfig& config, const time::DateTime& local) noexcept {
  if (config.source == StageSource::kManual) {
    StageInfo info;
    info.index = config.manual_stage < 3 ? config.manual_stage : 0;
    info.day_number = 0;
    info.stage_day = 0;
    info.calendar_used = false;
    info.calendar_valid = true;
    return info;
  }

  time::DateTime start;
  start.year = config.start_year;
  start.month = config.start_month;
  start.day = config.start_day;
  start.hour = 0;
  start.minute = 0;
  start.second = 0;
  if (!time::isValid(start) || !time::isValid(local)) {
    return fallbackStage(0);
  }

  const int32_t elapsed_days = time::daysBetween(start, local);
  if (elapsed_days < 0) {
    // Дата начала ещё не наступила: стадия неизвестна.
    return fallbackStage(0);
  }

  const int32_t day_number = elapsed_days + 1;  // день начала — первый
  const int32_t stage1 = config.stage1_days;
  const int32_t stage2 = config.stage2_days;

  StageInfo info;
  info.calendar_used = true;
  info.calendar_valid = true;
  info.day_number = day_number > 65535 ? 65535 : static_cast<uint16_t>(day_number);

  if (day_number <= stage1) {
    info.index = 0;
    info.stage_day = static_cast<uint16_t>(day_number);
  } else if (day_number <= stage1 + stage2) {
    info.index = 1;
    info.stage_day = static_cast<uint16_t>(day_number - stage1);
  } else {
    info.index = 2;
    const int32_t stage_day = day_number - stage1 - stage2;
    info.stage_day = stage_day > 65535 ? 65535 : static_cast<uint16_t>(stage_day);
  }
  return info;
}

}  // namespace stage
}  // namespace hydro