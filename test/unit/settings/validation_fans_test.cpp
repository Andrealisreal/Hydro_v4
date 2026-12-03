#include "hydro/settings/validation.hpp"
#include "test_framework.h"

namespace {

using hydro::settings::FanMode;
using hydro::settings::FieldId;
using hydro::settings::FloatPolarity;
using hydro::settings::kDefaults;
using hydro::settings::Settings;
using hydro::settings::validate;

/// @brief Недопустимое значение перечисления режима вентиляторов.
HYDRO_TEST(SettingsValidationFans, unknownFanMode_rejected) {
  Settings settings = kDefaults;
  settings.fan_mode = static_cast<FanMode>(7);
  HYDRO_CHECK_EQ(static_cast<int>(validate(settings).field), static_cast<int>(FieldId::kFanMode));
}

/// @brief В периодическом режиме дневные интервалы обязательны.
HYDRO_TEST(SettingsValidationFans, periodicModeDayIntervalTooShort_rejected) {
  Settings settings = kDefaults;
  settings.fan_mode = FanMode::kPeriodic;
  settings.fan_day_on_s = 9;
  HYDRO_CHECK_EQ(static_cast<int>(validate(settings).field),
                 static_cast<int>(FieldId::kFanDayIntervals));
}

/// @brief В периодическом режиме ночные интервалы обязательны.
HYDRO_TEST(SettingsValidationFans, periodicModeNightIntervalTooShort_rejected) {
  Settings settings = kDefaults;
  settings.fan_mode = FanMode::kPeriodic;
  settings.fan_night_off_s = 9;
  HYDRO_CHECK_EQ(static_cast<int>(validate(settings).field),
                 static_cast<int>(FieldId::kFanNightIntervals));
}

/// @brief В режимах «выкл» и «постоянно» интервалы не важны.
HYDRO_TEST(SettingsValidationFans, nonPeriodicMode_ignoresIntervals) {
  Settings settings = kDefaults;
  settings.fan_mode = FanMode::kAlways;
  settings.fan_day_on_s = 0;
  settings.fan_night_off_s = 0;
  HYDRO_CHECK(validate(settings).ok());
}

/// @brief Границы ночи не могут совпадать.
HYDRO_TEST(SettingsValidationFans, nightWindowEqualBounds_rejected) {
  Settings settings = kDefaults;
  settings.night_end = settings.night_start;
  HYDRO_CHECK_EQ(static_cast<int>(validate(settings).field),
                 static_cast<int>(FieldId::kNightWindow));
}

/// @brief Ночь может пересекать полночь.
HYDRO_TEST(SettingsValidationFans, nightWindowAcrossMidnight_accepted) {
  Settings settings = kDefaults;
  settings.night_start = {23, 30};
  settings.night_end = {5, 30};
  HYDRO_CHECK(validate(settings).ok());
}

/// @brief Недопустимое значение полярности поплавка минимума.
HYDRO_TEST(SettingsValidationFloats, unknownMinPolarity_rejected) {
  Settings settings = kDefaults;
  settings.float_min_polarity = static_cast<FloatPolarity>(2);
  HYDRO_CHECK_EQ(static_cast<int>(validate(settings).field),
                 static_cast<int>(FieldId::kFloatMinPolarity));
}

/// @brief Недопустимое значение полярности поплавка максимума.
HYDRO_TEST(SettingsValidationFloats, unknownMaxPolarity_rejected) {
  Settings settings = kDefaults;
  settings.float_max_polarity = static_cast<FloatPolarity>(2);
  HYDRO_CHECK_EQ(static_cast<int>(validate(settings).field),
                 static_cast<int>(FieldId::kFloatMaxPolarity));
}

/// @brief Смена полярности на заведомо допустимую проходит проверку.
HYDRO_TEST(SettingsValidationFloats, activeHigh_accepted) {
  Settings settings = kDefaults;
  settings.float_min_polarity = FloatPolarity::kActiveHigh;
  settings.float_max_polarity = FloatPolarity::kActiveHigh;
  HYDRO_CHECK(validate(settings).ok());
}

/// @brief Полярности могут различаться: один LOW, другой HIGH.
HYDRO_TEST(SettingsValidationFloats, mixedPolarities_accepted) {
  Settings settings = kDefaults;
  settings.float_min_polarity = FloatPolarity::kActiveLow;
  settings.float_max_polarity = FloatPolarity::kActiveHigh;
  HYDRO_CHECK(validate(settings).ok());
}

/// @brief Имена полей пригодны для сообщений об отказе.
HYDRO_TEST(SettingsValidationFloats, fieldNames_areNotEmpty) {
  HYDRO_CHECK(hydro::settings::fieldName(FieldId::kNone)[0] != '\0');
  HYDRO_CHECK(hydro::settings::fieldName(FieldId::kHeaterSetpoint)[0] != '\0');
  HYDRO_CHECK(hydro::settings::fieldName(FieldId::kFloatMinPolarity)[0] != '\0');
  HYDRO_CHECK(hydro::settings::fieldName(FieldId::kFloatMaxPolarity)[0] != '\0');
}

}  // namespace