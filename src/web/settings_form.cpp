#include "hydro/web/settings_form.hpp"

#include <cstring>

namespace hydro {
namespace web {
namespace {

using settings::FieldId;
using settings::Settings;

/// @brief Поле формы. Номер используется как индекс в массиве отметок.
enum class Key : uint8_t {
  kLightOn = 0,
  kLightOff,
  kHeaterSetpoint,
  kHeaterHysteresis,
  kHeaterPause,
  kPumpPwmLevel,
  kPumpPwmFrequency,
  kWateringStart,
  kWateringEnd,
  kStage1Run,
  kStage1Pause,
  kStage2Run,
  kStage2Pause,
  kStage3Run,
  kStage3Pause,
  kStageMode,
  kManualStage,
  kStage1Days,
  kStage2Days,
  kGrowStart,
  kFanMode,
  kFanDayOn,
  kFanDayOff,
  kFanNightOn,
  kFanNightOff,
  kNightStart,
  kNightEnd,
  kFloatMinPolarity,
  kFloatMaxPolarity,
  kUtcOffset,
  kAirTemperatureMin,
  kAirTemperatureMax,
  kHumidityMin,
  kHumidityMax,
  kCount,
};

constexpr uint8_t kKeyCount = static_cast<uint8_t>(Key::kCount);

struct KeyName {
  const char* name;
  Key key;
};

/// @brief Имена полей формы. Поиск линейный: записей 29, вызывается редко.
const KeyName kKeyNames[] = {
    {"light_on", Key::kLightOn},
    {"light_off", Key::kLightOff},
    {"heater_setpoint_c", Key::kHeaterSetpoint},
    {"heater_hysteresis_c", Key::kHeaterHysteresis},
    {"heater_min_pause_s", Key::kHeaterPause},
    {"pump_pwm_level", Key::kPumpPwmLevel},
    {"pump_pwm_freq_hz", Key::kPumpPwmFrequency},
    {"watering_start", Key::kWateringStart},
    {"watering_end", Key::kWateringEnd},
    {"stage1_run_s", Key::kStage1Run},
    {"stage1_pause_min", Key::kStage1Pause},
    {"stage2_run_s", Key::kStage2Run},
    {"stage2_pause_min", Key::kStage2Pause},
    {"stage3_run_s", Key::kStage3Run},
    {"stage3_pause_min", Key::kStage3Pause},
    {"stage_mode", Key::kStageMode},
    {"manual_stage", Key::kManualStage},
    {"stage1_days", Key::kStage1Days},
    {"stage2_days", Key::kStage2Days},
    {"grow_start", Key::kGrowStart},
    {"fan_mode", Key::kFanMode},
    {"fan_day_on_s", Key::kFanDayOn},
    {"fan_day_off_s", Key::kFanDayOff},
    {"fan_night_on_s", Key::kFanNightOn},
    {"fan_night_off_s", Key::kFanNightOff},
    {"night_start", Key::kNightStart},
    {"night_end", Key::kNightEnd},
    {"float_min_polarity", Key::kFloatMinPolarity},
    {"float_max_polarity", Key::kFloatMaxPolarity},
    {"utc_offset_minutes", Key::kUtcOffset},
    {"air_temperature_min_c", Key::kAirTemperatureMin},
    {"air_temperature_max_c", Key::kAirTemperatureMax},
    {"humidity_min_percent", Key::kHumidityMin},
    {"humidity_max_percent", Key::kHumidityMax},
};

constexpr uint8_t kKeyNameCount = sizeof(kKeyNames) / sizeof(kKeyNames[0]);

/// @brief Поле настроек, к которому относится ключ формы.
FieldId fieldForKey(Key key) noexcept {
  switch (key) {
    case Key::kLightOn:
      return FieldId::kLightOn;
    case Key::kLightOff:
      return FieldId::kLightOff;
    case Key::kHeaterSetpoint:
      return FieldId::kHeaterSetpoint;
    case Key::kHeaterHysteresis:
      return FieldId::kHeaterHysteresis;
    case Key::kHeaterPause:
      return FieldId::kHeaterMinPause;
    case Key::kPumpPwmLevel:
      return FieldId::kPumpPwmLevel;
    case Key::kPumpPwmFrequency:
      return FieldId::kPumpPwmFrequency;
    case Key::kWateringStart:
      return FieldId::kWateringWindowStart;
    case Key::kWateringEnd:
      return FieldId::kWateringWindowEnd;
    case Key::kStage1Run:
    case Key::kStage2Run:
    case Key::kStage3Run:
      return FieldId::kStageRunSeconds;
    case Key::kStage1Pause:
    case Key::kStage2Pause:
    case Key::kStage3Pause:
      return FieldId::kStagePauseMinutes;
    case Key::kStageMode:
      return FieldId::kStageMode;
    case Key::kManualStage:
      return FieldId::kManualStage;
    case Key::kStage1Days:
      return FieldId::kStage1Days;
    case Key::kStage2Days:
      return FieldId::kStage2Days;
    case Key::kGrowStart:
      return FieldId::kGrowStartDate;
    case Key::kFanMode:
      return FieldId::kFanMode;
    case Key::kFanDayOn:
    case Key::kFanDayOff:
      return FieldId::kFanDayIntervals;
    case Key::kFanNightOn:
    case Key::kFanNightOff:
      return FieldId::kFanNightIntervals;
    case Key::kNightStart:
    case Key::kNightEnd:
      return FieldId::kNightWindow;
    case Key::kFloatMinPolarity:
      return FieldId::kFloatMinPolarity;
    case Key::kFloatMaxPolarity:
      return FieldId::kFloatMaxPolarity;
    case Key::kUtcOffset:
      return FieldId::kUtcOffset;
    case Key::kAirTemperatureMin:
    case Key::kAirTemperatureMax:
      return FieldId::kAirTemperatureRange;
    case Key::kHumidityMin:
    case Key::kHumidityMax:
      return FieldId::kHumidityRange;
    case Key::kCount:
      break;
  }
  return FieldId::kNone;
}
bool equals(const char* text, size_t length, const char* expected) noexcept {
  const size_t expected_length = std::strlen(expected);
  return length == expected_length && std::memcmp(text, expected, length) == 0;
}

bool parseUnsigned(const char* text, size_t length, uint32_t& out) noexcept {
  if (length == 0 || length > 9) {
    return false;
  }
  uint32_t value = 0;
  for (size_t index = 0; index < length; ++index) {
    const char symbol = text[index];
    if (symbol < '0' || symbol > '9') {
      return false;
    }
    value = value * 10U + static_cast<uint32_t>(symbol - '0');
  }
  out = value;
  return true;
}

bool parseUint16(const char* text, size_t length, uint16_t& out) noexcept {
  uint32_t value = 0;
  if (!parseUnsigned(text, length, value) || value > 0xFFFFu) {
    return false;
  }
  out = static_cast<uint16_t>(value);
  return true;
}

bool parseUint8(const char* text, size_t length, uint8_t& out) noexcept {
  uint32_t value = 0;
  if (!parseUnsigned(text, length, value) || value > 0xFFu) {
    return false;
  }
  out = static_cast<uint8_t>(value);
  return true;
}

bool parseSigned(const char* text, size_t length, int32_t& out) noexcept {
  bool negative = false;
  if (length > 0 && (text[0] == '-' || text[0] == '+')) {
    negative = text[0] == '-';
    ++text;
    --length;
  }
  uint32_t magnitude = 0;
  if (!parseUnsigned(text, length, magnitude) || magnitude > 0x7FFFFFFFu) {
    return false;
  }
  out = negative ? -static_cast<int32_t>(magnitude) : static_cast<int32_t>(magnitude);
  return true;
}

/// @brief Разобрать температуру в десятых долях: «20.0», «20», «-1.5».
bool parseTenths(const char* text, size_t length, int16_t& out) noexcept {
  bool negative = false;
  if (length > 0 && (text[0] == '-' || text[0] == '+')) {
    negative = text[0] == '-';
    ++text;
    --length;
  }
  size_t index = 0;
  uint32_t whole = 0;
  size_t digits = 0;
  while (index < length && text[index] >= '0' && text[index] <= '9') {
    whole = whole * 10U + static_cast<uint32_t>(text[index] - '0');
    ++index;
    ++digits;
  }
  if (digits == 0 || digits > 4) {
    return false;
  }
  uint32_t tenths = 0;
  if (index < length) {
    // Допускается ровно одна цифра после точки: страница присылает «20.0».
    if (text[index] != '.' || index + 2 != length) {
      return false;
    }
    const char fraction = text[index + 1];
    if (fraction < '0' || fraction > '9') {
      return false;
    }
    tenths = static_cast<uint32_t>(fraction - '0');
  }
  int32_t value = static_cast<int32_t>(whole) * 10 + static_cast<int32_t>(tenths);
  if (negative) {
    value = -value;
  }
  if (value < -32768 || value > 32767) {
    return false;
  }
  out = static_cast<int16_t>(value);
  return true;
}

/// @brief Разобрать целый процент и сохранить его в сотых долях.
bool parsePercent(const char* text, size_t length, uint16_t& out) noexcept {
  uint32_t value = 0;
  if (!parseUnsigned(text, length, value) || value > 100U) {
    return false;
  }
  out = static_cast<uint16_t>(value * 100U);
  return true;
}

/// @brief Разобрать время суток: «06:00», «6:30».
bool parseTime(const char* text, size_t length, settings::TimeOfDay& out) noexcept {
  size_t separator = length;
  for (size_t index = 0; index < length; ++index) {
    if (text[index] == ':') {
      separator = index;
      break;
    }
  }
  if (separator == length || separator == 0 || separator > 2) {
    return false;
  }
  uint32_t hour = 0;
  uint32_t minute = 0;
  if (!parseUnsigned(text, separator, hour)) {
    return false;
  }
  if (!parseUnsigned(text + separator + 1, length - separator - 1, minute)) {
    return false;
  }
  // Диапазоны проверяет settings::validate(): здесь только разбор.
  out.hour = static_cast<uint8_t>(hour);
  out.minute = static_cast<uint8_t>(minute);
  return true;
}

/// @brief Разобрать дату начала выращивания: «2026-01-01».
bool parseDate(const char* text, size_t length, Settings& out) noexcept {
  if (length != 10 || text[4] != '-' || text[7] != '-') {
    return false;
  }
  uint32_t year = 0;
  uint32_t month = 0;
  uint32_t day = 0;
  if (!parseUnsigned(text, 4, year) || !parseUnsigned(text + 5, 2, month) ||
      !parseUnsigned(text + 8, 2, day)) {
    return false;
  }
  out.grow_start_year = static_cast<uint16_t>(year);
  out.grow_start_month = static_cast<uint8_t>(month);
  out.grow_start_day = static_cast<uint8_t>(day);
  return true;
}
/// @brief Разобрать полярность поплавка: `low` или `high`.
bool parsePolarity(const char* value, size_t length, settings::FloatPolarity& out) noexcept {
  if (equals(value, length, "low")) {
    out = settings::FloatPolarity::kActiveLow;
    return true;
  }
  if (equals(value, length, "high")) {
    out = settings::FloatPolarity::kActiveHigh;
    return true;
  }
  return false;
}

/// @brief Записать значение поля.
bool assign(Key key, const char* value, size_t length, Settings& out) noexcept {
  switch (key) {
    case Key::kLightOn:
      return parseTime(value, length, out.light_on);
    case Key::kLightOff:
      return parseTime(value, length, out.light_off);
    case Key::kHeaterSetpoint:
      return parseTenths(value, length, out.heater_setpoint_c10);
    case Key::kHeaterHysteresis: {
      int16_t tenths = 0;
      if (!parseTenths(value, length, tenths)) {
        return false;
      }
      out.heater_hysteresis_c10 = static_cast<uint16_t>(tenths);
      return true;
    }
    case Key::kHeaterPause:
      return parseUint16(value, length, out.heater_min_pause_s);
    case Key::kPumpPwmLevel:
      return parseUint16(value, length, out.pump_pwm_level);
    case Key::kPumpPwmFrequency:
      return parseUint16(value, length, out.pump_pwm_freq_hz);
    case Key::kWateringStart:
      return parseTime(value, length, out.watering_window_start);
    case Key::kWateringEnd:
      return parseTime(value, length, out.watering_window_end);
    case Key::kStage1Run:
      return parseUint16(value, length, out.stages[0].run_seconds);
    case Key::kStage1Pause:
      return parseUint16(value, length, out.stages[0].pause_minutes);
    case Key::kStage2Run:
      return parseUint16(value, length, out.stages[1].run_seconds);
    case Key::kStage2Pause:
      return parseUint16(value, length, out.stages[1].pause_minutes);
    case Key::kStage3Run:
      return parseUint16(value, length, out.stages[2].run_seconds);
    case Key::kStage3Pause:
      return parseUint16(value, length, out.stages[2].pause_minutes);
    case Key::kStageMode:
      if (equals(value, length, "manual")) {
        out.stage_mode = settings::StageMode::kManual;
        return true;
      }
      if (equals(value, length, "calendar")) {
        out.stage_mode = settings::StageMode::kCalendar;
        return true;
      }
      return false;
    case Key::kManualStage: {
      // На странице стадии нумеруются с 1, в настройках — с 0.
      uint32_t number = 0;
      if (!parseUnsigned(value, length, number) || number < 1 || number > settings::kStageCount) {
        return false;
      }
      out.manual_stage = static_cast<uint8_t>(number - 1);
      return true;
    }
    case Key::kStage1Days:
      return parseUint8(value, length, out.stage1_days);
    case Key::kStage2Days:
      return parseUint8(value, length, out.stage2_days);
    case Key::kGrowStart:
      return parseDate(value, length, out);
    case Key::kFanMode:
      if (equals(value, length, "off")) {
        out.fan_mode = settings::FanMode::kOff;
        return true;
      }
      if (equals(value, length, "always")) {
        out.fan_mode = settings::FanMode::kAlways;
        return true;
      }
      if (equals(value, length, "periodic")) {
        out.fan_mode = settings::FanMode::kPeriodic;
        return true;
      }
      return false;
    case Key::kFanDayOn:
      return parseUint16(value, length, out.fan_day_on_s);
    case Key::kFanDayOff:
      return parseUint16(value, length, out.fan_day_off_s);
    case Key::kFanNightOn:
      return parseUint16(value, length, out.fan_night_on_s);
    case Key::kFanNightOff:
      return parseUint16(value, length, out.fan_night_off_s);
    case Key::kNightStart:
      return parseTime(value, length, out.night_start);
    case Key::kNightEnd:
      return parseTime(value, length, out.night_end);
    case Key::kFloatMinPolarity:
      return parsePolarity(value, length, out.float_min_polarity);
    case Key::kFloatMaxPolarity:
      return parsePolarity(value, length, out.float_max_polarity);
    case Key::kUtcOffset: {
      int32_t minutes = 0;
      if (!parseSigned(value, length, minutes)) {
        return false;
      }
      out.utc_offset_minutes = static_cast<int16_t>(minutes);
      return true;
    }
    case Key::kAirTemperatureMin:
      return parseTenths(value, length, out.air_temperature_min_c10);
    case Key::kAirTemperatureMax:
      return parseTenths(value, length, out.air_temperature_max_c10);
    case Key::kHumidityMin:
      return parsePercent(value, length, out.humidity_min_centi_percent);
    case Key::kHumidityMax:
      return parsePercent(value, length, out.humidity_max_centi_percent);
    case Key::kCount:
      break;
  }
  return false;
}
bool findKey(const char* name, size_t length, Key& key) noexcept {
  for (uint8_t index = 0; index < kKeyNameCount; ++index) {
    if (equals(name, length, kKeyNames[index].name)) {
      key = kKeyNames[index].key;
      return true;
    }
  }
  return false;
}

}  // namespace

const char* formFieldName(settings::FieldId field) noexcept {
  for (uint8_t index = 0; index < kKeyNameCount; ++index) {
    if (fieldForKey(kKeyNames[index].key) == field) {
      return kKeyNames[index].name;
    }
  }
  return "unknown";
}

bool parseSettingsForm(const char* body, size_t length, Settings& out,
                       FieldId& failed_field) noexcept {
  failed_field = FieldId::kNone;
  if (body == nullptr || length == 0) {
    failed_field = FieldId::kSchemaVersion;
    return false;
  }

  Settings parsed{};
  parsed.schema_version = settings::kSchemaVersion;
  bool seen[kKeyCount] = {};

  size_t position = 0;
  while (position < length) {
    // Параметры разделяются переводом строки (text/plain) либо амперсандом:
    // второй вариант удобен для ручных запросов.
    size_t end = position;
    while (end < length && body[end] != '\n' && body[end] != '&') {
      ++end;
    }
    size_t line_end = end;
    if (line_end > position && body[line_end - 1] == '\r') {
      --line_end;
    }
    if (line_end > position) {
      const char* line = body + position;
      const size_t line_length = line_end - position;
      size_t separator = line_length;
      for (size_t index = 0; index < line_length; ++index) {
        if (line[index] == '=') {
          separator = index;
          break;
        }
      }
      if (separator != line_length) {
        Key key = Key::kCount;
        if (findKey(line, separator, key)) {
          if (!assign(key, line + separator + 1, line_length - separator - 1, parsed)) {
            failed_field = fieldForKey(key);
            return false;
          }
          seen[static_cast<uint8_t>(key)] = true;
        }
        // Неизвестные ключи пропускаются: форма может нести лишние поля.
      }
    }
    position = (end < length) ? end + 1 : length;
  }

  // Все поля обязательны: иначе неполная отправка молча оставила бы часть
  // настроек прежними, и оператор не понял бы, что изменилось.
  for (uint8_t index = 0; index < kKeyCount; ++index) {
    if (!seen[index]) {
      failed_field = fieldForKey(static_cast<Key>(index));
      return false;
    }
  }

  out = parsed;
  return true;
}

}  // namespace web
}  // namespace hydro