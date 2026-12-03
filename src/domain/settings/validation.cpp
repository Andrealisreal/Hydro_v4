#include "hydro/settings/validation.hpp"

namespace hydro {
namespace settings {
namespace {

// Допустимые границы значений. Источник — docs/design/settings.md.
constexpr int16_t kMinSetpointC10 = 100;  // 10.0 °C
constexpr int16_t kMaxSetpointC10 = 400;  // 40.0 °C
constexpr int16_t kMinAirTemperatureC10 = -400;
constexpr int16_t kMaxAirTemperatureC10 = 850;
constexpr uint16_t kMinHysteresisC10 = 2;   // 0.2 °C
constexpr uint16_t kMaxHysteresisC10 = 50;  // 5.0 °C
constexpr uint16_t kMinHeaterPauseS = 30;
constexpr uint16_t kMaxHeaterPauseS = 3600;
constexpr uint16_t kMaxPwmLevel = 4095;  // 12 бит, как у модуля 0x10
constexpr uint16_t kMinPwmFreqHz = 1;
constexpr uint16_t kMaxPwmFreqHz = 12000;  // предел модуля 0x10
constexpr uint16_t kMinRunSeconds = 1;
constexpr uint16_t kMaxRunSeconds = 3600;
constexpr uint16_t kMinPauseMinutes = 1;
constexpr uint16_t kMaxPauseMinutes = 1440;  // сутки
constexpr uint8_t kMinStageDays = 1;
constexpr uint8_t kMaxStageDays = 60;
constexpr uint16_t kMinYear = 2024;
constexpr uint16_t kMaxYear = 2100;
constexpr uint16_t kMinFanSeconds = 10;
constexpr uint16_t kMaxFanSeconds = 3600;
constexpr int16_t kMinUtcOffsetMinutes = -720;  // UTC-12:00
constexpr int16_t kMaxUtcOffsetMinutes = 840;   // UTC+14:00

/// @brief Время суток в допустимых пределах.
bool validTime(const TimeOfDay& time) noexcept {
  return time.hour <= 23 && time.minute <= 59;
}

/// @brief Совпадение моментов времени.
bool sameTime(const TimeOfDay& lhs, const TimeOfDay& rhs) noexcept {
  return lhs.hour == rhs.hour && lhs.minute == rhs.minute;
}

/// @brief Значение перечисления входит в известный набор.
bool validStageMode(StageMode mode) noexcept {
  return mode == StageMode::kManual || mode == StageMode::kCalendar;
}

bool validFanMode(FanMode mode) noexcept {
  return mode == FanMode::kOff || mode == FanMode::kAlways || mode == FanMode::kPeriodic;
}

bool validPolarity(FloatPolarity polarity) noexcept {
  return polarity == FloatPolarity::kActiveLow || polarity == FloatPolarity::kActiveHigh;
}

/// @brief Длительность стадии в допустимых пределах.
bool validStageDays(uint8_t days) noexcept {
  return days >= kMinStageDays && days <= kMaxStageDays;
}

/// @brief Периодический интервал вентиляторов в допустимых пределах.
bool validFanInterval(uint16_t seconds) noexcept {
  return seconds >= kMinFanSeconds && seconds <= kMaxFanSeconds;
}

}  // namespace

const char* fieldName(FieldId field) noexcept {
  switch (field) {
    case FieldId::kNone:
      return "none";
    case FieldId::kSchemaVersion:
      return "schema_version";
    case FieldId::kLightOn:
      return "light_on";
    case FieldId::kLightOff:
      return "light_off";
    case FieldId::kLightInterval:
      return "light_interval";
    case FieldId::kHeaterSetpoint:
      return "heater_setpoint";
    case FieldId::kHeaterHysteresis:
      return "heater_hysteresis";
    case FieldId::kHeaterMinPause:
      return "heater_min_pause";
    case FieldId::kPumpPwmLevel:
      return "pump_pwm_level";
    case FieldId::kPumpPwmFrequency:
      return "pump_pwm_frequency";
    case FieldId::kWateringWindowStart:
      return "watering_window_start";
    case FieldId::kWateringWindowEnd:
      return "watering_window_end";
    case FieldId::kWateringWindow:
      return "watering_window";
    case FieldId::kStageRunSeconds:
      return "stage_run_seconds";
    case FieldId::kStagePauseMinutes:
      return "stage_pause_minutes";
    case FieldId::kStageMode:
      return "stage_mode";
    case FieldId::kManualStage:
      return "manual_stage";
    case FieldId::kStage1Days:
      return "stage1_days";
    case FieldId::kStage2Days:
      return "stage2_days";
    case FieldId::kGrowStartDate:
      return "grow_start_date";
    case FieldId::kFanMode:
      return "fan_mode";
    case FieldId::kFanDayIntervals:
      return "fan_day_intervals";
    case FieldId::kFanNightIntervals:
      return "fan_night_intervals";
    case FieldId::kNightWindow:
      return "night_window";
    case FieldId::kFloatMinPolarity:
      return "float_min_polarity";
    case FieldId::kFloatMaxPolarity:
      return "float_max_polarity";
    case FieldId::kUtcOffset:
      return "utc_offset";
    case FieldId::kAirTemperatureRange:
      return "air_temperature_range";
    case FieldId::kHumidityRange:
      return "humidity_range";
  }
  return "unknown";
}

ValidationResult validate(const Settings& settings) noexcept {
  if (settings.schema_version != kSchemaVersion) {
    return ValidationResult{FieldId::kSchemaVersion};
  }

  // Освещение: моменты корректны и различаются, иначе расписание вырождается
  // и свет не переключается (план §3.2.2).
  if (!validTime(settings.light_on)) {
    return ValidationResult{FieldId::kLightOn};
  }
  if (!validTime(settings.light_off)) {
    return ValidationResult{FieldId::kLightOff};
  }
  if (sameTime(settings.light_on, settings.light_off)) {
    return ValidationResult{FieldId::kLightInterval};
  }

  // Нагрев (план §3.3).
  if (settings.heater_setpoint_c10 < kMinSetpointC10 ||
      settings.heater_setpoint_c10 > kMaxSetpointC10) {
    return ValidationResult{FieldId::kHeaterSetpoint};
  }
  if (settings.heater_hysteresis_c10 < kMinHysteresisC10 ||
      settings.heater_hysteresis_c10 > kMaxHysteresisC10) {
    return ValidationResult{FieldId::kHeaterHysteresis};
  }
  if (settings.heater_min_pause_s < kMinHeaterPauseS ||
      settings.heater_min_pause_s > kMaxHeaterPauseS) {
    return ValidationResult{FieldId::kHeaterMinPause};
  }

  // Насос: ШИМ формирует модуль 0x10 (AGENTS.md §9.2).
  if (settings.pump_pwm_level > kMaxPwmLevel) {
    return ValidationResult{FieldId::kPumpPwmLevel};
  }
  if (settings.pump_pwm_freq_hz < kMinPwmFreqHz || settings.pump_pwm_freq_hz > kMaxPwmFreqHz) {
    return ValidationResult{FieldId::kPumpPwmFrequency};
  }

  // Окно полива (план §3.1.3): границы корректны и не совпадают.
  if (!validTime(settings.watering_window_start)) {
    return ValidationResult{FieldId::kWateringWindowStart};
  }
  if (!validTime(settings.watering_window_end)) {
    return ValidationResult{FieldId::kWateringWindowEnd};
  }
  if (sameTime(settings.watering_window_start, settings.watering_window_end)) {
    return ValidationResult{FieldId::kWateringWindow};
  }

  // Стадии (план §3.1.1).
  for (uint8_t i = 0; i < kStageCount; ++i) {
    if (settings.stages[i].run_seconds < kMinRunSeconds ||
        settings.stages[i].run_seconds > kMaxRunSeconds) {
      return ValidationResult{FieldId::kStageRunSeconds};
    }
    if (settings.stages[i].pause_minutes < kMinPauseMinutes ||
        settings.stages[i].pause_minutes > kMaxPauseMinutes) {
      return ValidationResult{FieldId::kStagePauseMinutes};
    }
  }

  // Выбор стадии (план §3.6.2–3.6.3).
  if (!validStageMode(settings.stage_mode)) {
    return ValidationResult{FieldId::kStageMode};
  }
  if (settings.manual_stage >= kStageCount) {
    return ValidationResult{FieldId::kManualStage};
  }
  if (!validStageDays(settings.stage1_days)) {
    return ValidationResult{FieldId::kStage1Days};
  }
  if (!validStageDays(settings.stage2_days)) {
    return ValidationResult{FieldId::kStage2Days};
  }
  if (settings.grow_start_year < kMinYear || settings.grow_start_year > kMaxYear ||
      settings.grow_start_month < 1 || settings.grow_start_month > 12 ||
      settings.grow_start_day < 1 || settings.grow_start_day > 31) {
    return ValidationResult{FieldId::kGrowStartDate};
  }

  // Вентиляторы (план §3.4).
  if (!validFanMode(settings.fan_mode)) {
    return ValidationResult{FieldId::kFanMode};
  }
  if (settings.fan_mode == FanMode::kPeriodic) {
    if (!validFanInterval(settings.fan_day_on_s) || !validFanInterval(settings.fan_day_off_s)) {
      return ValidationResult{FieldId::kFanDayIntervals};
    }
    if (!validFanInterval(settings.fan_night_on_s) || !validFanInterval(settings.fan_night_off_s)) {
      return ValidationResult{FieldId::kFanNightIntervals};
    }
  }
  if (!validTime(settings.night_start) || !validTime(settings.night_end) ||
      sameTime(settings.night_start, settings.night_end)) {
    return ValidationResult{FieldId::kNightWindow};
  }

  // Поплавки (Б5): полярность у каждого своя.
  if (!validPolarity(settings.float_min_polarity)) {
    return ValidationResult{FieldId::kFloatMinPolarity};
  }
  if (!validPolarity(settings.float_max_polarity)) {
    return ValidationResult{FieldId::kFloatMaxPolarity};
  }

  // Часовой пояс (план §3.7): без него местное время недостоверно.
  if (settings.utc_offset_minutes < kMinUtcOffsetMinutes ||
      settings.utc_offset_minutes > kMaxUtcOffsetMinutes) {
    return ValidationResult{FieldId::kUtcOffset};
  }

  if (settings.air_temperature_min_c10 < kMinAirTemperatureC10 ||
      settings.air_temperature_max_c10 > kMaxAirTemperatureC10 ||
      settings.air_temperature_min_c10 >= settings.air_temperature_max_c10) {
    return ValidationResult{FieldId::kAirTemperatureRange};
  }
  if (settings.humidity_min_centi_percent >= settings.humidity_max_centi_percent ||
      settings.humidity_max_centi_percent > 10000) {
    return ValidationResult{FieldId::kHumidityRange};
  }

  return ValidationResult{FieldId::kNone};
}

}  // namespace settings
}  // namespace hydro
