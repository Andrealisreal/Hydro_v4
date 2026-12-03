#include "hydro/settings/validation.hpp"

#include "test_framework.h"

namespace {

using hydro::settings::FieldId;
using hydro::settings::kDefaults;
using hydro::settings::Settings;
using hydro::settings::validate;

/// @brief Набор по умолчанию проходит проверку.
HYDRO_TEST(SettingsValidation, defaults_areValid) {
  HYDRO_CHECK(validate(kDefaults).ok());
}

/// @brief Версия схемы обязана совпадать с текущей.
HYDRO_TEST(SettingsValidation, wrongSchemaVersion_rejected) {
  Settings settings = kDefaults;
  settings.schema_version = 99;
  HYDRO_CHECK_EQ(static_cast<int>(validate(settings).field),
                 static_cast<int>(FieldId::kSchemaVersion));
}

/// @brief Нулевой номер часа недопустим.
HYDRO_TEST(SettingsValidation, lightOnHourAbove23_rejected) {
  Settings settings = kDefaults;
  settings.light_on.hour = 24;
  HYDRO_CHECK_EQ(static_cast<int>(validate(settings).field), static_cast<int>(FieldId::kLightOn));
}

/// @brief Минуты ограничены 59.
HYDRO_TEST(SettingsValidation, lightOffMinuteAbove59_rejected) {
  Settings settings = kDefaults;
  settings.light_off.minute = 60;
  HYDRO_CHECK_EQ(static_cast<int>(validate(settings).field), static_cast<int>(FieldId::kLightOff));
}

/// @brief Совпадающие границы освещения дают вырожденное расписание.
HYDRO_TEST(SettingsValidation, lightIntervalEqual_rejected) {
  Settings settings = kDefaults;
  settings.light_off = settings.light_on;
  HYDRO_CHECK_EQ(static_cast<int>(validate(settings).field),
                 static_cast<int>(FieldId::kLightInterval));
}

/// @brief Переход освещения через полночь допустим.
HYDRO_TEST(SettingsValidation, lightIntervalAcrossMidnight_accepted) {
  Settings settings = kDefaults;
  settings.light_on = {20, 30};
  settings.light_off = {4, 15};
  HYDRO_CHECK(validate(settings).ok());
}

/// @brief Нижняя граница уставки нагрева.
HYDRO_TEST(SettingsValidation, heaterSetpointBelowMinimum_rejected) {
  Settings settings = kDefaults;
  settings.heater_setpoint_c10 = 99;
  HYDRO_CHECK_EQ(static_cast<int>(validate(settings).field),
                 static_cast<int>(FieldId::kHeaterSetpoint));
}

/// @brief Верхняя граница уставки нагрева.
HYDRO_TEST(SettingsValidation, heaterSetpointAboveMaximum_rejected) {
  Settings settings = kDefaults;
  settings.heater_setpoint_c10 = 401;
  HYDRO_CHECK_EQ(static_cast<int>(validate(settings).field),
                 static_cast<int>(FieldId::kHeaterSetpoint));
}

/// @brief Границы уставки включительно допустимы.
HYDRO_TEST(SettingsValidation, heaterSetpointBoundaries_accepted) {
  Settings settings = kDefaults;
  settings.heater_setpoint_c10 = 100;
  HYDRO_CHECK(validate(settings).ok());
  settings.heater_setpoint_c10 = 400;
  HYDRO_CHECK(validate(settings).ok());
}

/// @brief Гистерезис не может быть нулевым: реле будет дребезжать.
HYDRO_TEST(SettingsValidation, heaterHysteresisZero_rejected) {
  Settings settings = kDefaults;
  settings.heater_hysteresis_c10 = 0;
  HYDRO_CHECK_EQ(static_cast<int>(validate(settings).field),
                 static_cast<int>(FieldId::kHeaterHysteresis));
}

/// @brief Слишком большая минимальная пауза нагрева недопустима.
HYDRO_TEST(SettingsValidation, heaterMinPauseAboveMaximum_rejected) {
  Settings settings = kDefaults;
  settings.heater_min_pause_s = 3601;
  HYDRO_CHECK_EQ(static_cast<int>(validate(settings).field),
                 static_cast<int>(FieldId::kHeaterMinPause));
}

/// @brief Уровень ШИМ ограничен 12 битами.
HYDRO_TEST(SettingsValidation, pumpPwmLevelAbove4095_rejected) {
  Settings settings = kDefaults;
  settings.pump_pwm_level = 4096;
  HYDRO_CHECK_EQ(static_cast<int>(validate(settings).field),
                 static_cast<int>(FieldId::kPumpPwmLevel));
}

/// @brief Нулевая мощность ШИМ допустима: полив отключён (план §3.1.9).
HYDRO_TEST(SettingsValidation, pumpPwmLevelZero_accepted) {
  Settings settings = kDefaults;
  settings.pump_pwm_level = 0;
  HYDRO_CHECK(validate(settings).ok());
}

/// @brief Частота ШИМ ограничена возможностями модуля 0x10.
HYDRO_TEST(SettingsValidation, pumpPwmFrequencyAboveLimit_rejected) {
  Settings settings = kDefaults;
  settings.pump_pwm_freq_hz = 12001;
  HYDRO_CHECK_EQ(static_cast<int>(validate(settings).field),
                 static_cast<int>(FieldId::kPumpPwmFrequency));
}

/// @brief Нулевая частота ШИМ недопустима.
HYDRO_TEST(SettingsValidation, pumpPwmFrequencyZero_rejected) {
  Settings settings = kDefaults;
  settings.pump_pwm_freq_hz = 0;
  HYDRO_CHECK_EQ(static_cast<int>(validate(settings).field),
                 static_cast<int>(FieldId::kPumpPwmFrequency));
}

/// @brief Границы окна полива проверяются по отдельности.
HYDRO_TEST(SettingsValidation, wateringWindowEndInvalid_rejected) {
  Settings settings = kDefaults;
  settings.watering_window_end.hour = 25;
  HYDRO_CHECK_EQ(static_cast<int>(validate(settings).field),
                 static_cast<int>(FieldId::kWateringWindowEnd));
}

/// @brief Пустое окно полива недопустимо.
HYDRO_TEST(SettingsValidation, wateringWindowEqualBounds_rejected) {
  Settings settings = kDefaults;
  settings.watering_window_end = settings.watering_window_start;
  HYDRO_CHECK_EQ(static_cast<int>(validate(settings).field),
                 static_cast<int>(FieldId::kWateringWindow));
}

/// @brief Окно полива может пересекать полночь.
HYDRO_TEST(SettingsValidation, wateringWindowAcrossMidnight_accepted) {
  Settings settings = kDefaults;
  settings.watering_window_start = {23, 0};
  settings.watering_window_end = {5, 0};
  HYDRO_CHECK(validate(settings).ok());
}

/// @brief Границы температуры воздуха ограничены диапазоном датчика.
HYDRO_TEST(SettingsValidation, airTemperatureOutsideSensorRange_rejected) {
  Settings settings = kDefaults;
  settings.air_temperature_min_c10 = -401;
  HYDRO_CHECK_EQ(static_cast<int>(validate(settings).field),
                 static_cast<int>(FieldId::kAirTemperatureRange));

  settings = kDefaults;
  settings.air_temperature_max_c10 = 851;
  HYDRO_CHECK_EQ(static_cast<int>(validate(settings).field),
                 static_cast<int>(FieldId::kAirTemperatureRange));
}

/// @brief Нижняя граница климата обязана быть меньше верхней.
HYDRO_TEST(SettingsValidation, climateThresholdsEqual_rejected) {
  Settings settings = kDefaults;
  settings.air_temperature_max_c10 = settings.air_temperature_min_c10;
  HYDRO_CHECK_EQ(static_cast<int>(validate(settings).field),
                 static_cast<int>(FieldId::kAirTemperatureRange));

  settings = kDefaults;
  settings.humidity_max_centi_percent = settings.humidity_min_centi_percent;
  HYDRO_CHECK_EQ(static_cast<int>(validate(settings).field),
                 static_cast<int>(FieldId::kHumidityRange));
}

}  // namespace