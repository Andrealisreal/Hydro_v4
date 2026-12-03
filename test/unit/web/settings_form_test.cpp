#include "hydro/web/settings_form.hpp"

#include <string>

#include "test_framework.h"

namespace {

using hydro::settings::FieldId;
using hydro::settings::Settings;
using hydro::web::formFieldName;
using hydro::web::parseSettingsForm;

/// @brief Полное тело формы: все поля обязательны, поэтому список длинный.
std::string validBody() {
  return "light_on=06:00\n"
         "light_off=22:00\n"
         "heater_setpoint_c=20.0\n"
         "heater_hysteresis_c=1.0\n"
         "heater_min_pause_s=300\n"
         "pump_pwm_level=4095\n"
         "pump_pwm_freq_hz=12000\n"
         "watering_start=06:00\n"
         "watering_end=22:00\n"
         "stage1_run_s=20\n"
         "stage1_pause_min=480\n"
         "stage2_run_s=30\n"
         "stage2_pause_min=240\n"
         "stage3_run_s=40\n"
         "stage3_pause_min=120\n"
         "stage_mode=manual\n"
         "manual_stage=1\n"
         "stage1_days=10\n"
         "stage2_days=20\n"
         "grow_start=2026-01-01\n"
         "fan_mode=periodic\n"
         "fan_day_on_s=60\n"
         "fan_day_off_s=180\n"
         "fan_night_on_s=60\n"
         "fan_night_off_s=1800\n"
         "night_start=22:00\n"
         "night_end=06:00\n"
         "float_min_polarity=low\n"
         "float_max_polarity=low\n"
         "utc_offset_minutes=240\n"
         "air_temperature_min_c=18.0\n"
         "air_temperature_max_c=28.0\n"
         "humidity_min_percent=40\n"
         "humidity_max_percent=70\n";
}

bool parse(const std::string& body, Settings& out, FieldId& failed) {
  return parseSettingsForm(body.c_str(), body.size(), out, failed);
}

/// @brief Заменить значение одного поля в теле формы.
std::string withField(const std::string& body, const std::string& name, const std::string& value) {
  const std::string key = name + "=";
  const size_t start = body.find(key);
  if (start == std::string::npos) {
    return body;
  }
  const size_t value_start = start + key.size();
  const size_t end = body.find('\n', value_start);
  std::string result = body.substr(0, value_start);
  result += value;
  result += body.substr(end);
  return result;
}

/// @brief Убрать поле из тела формы.
std::string withoutField(const std::string& body, const std::string& name) {
  const std::string key = name + "=";
  const size_t start = body.find(key);
  if (start == std::string::npos) {
    return body;
  }
  const size_t end = body.find('\n', start);
  return body.substr(0, start) + body.substr(end + 1);
}

}  // namespace
HYDRO_TEST(SettingsForm, Parse_validBody_fillsAllFields) {
  Settings parsed{};
  FieldId failed = FieldId::kNone;
  HYDRO_CHECK(parse(validBody(), parsed, failed));

  HYDRO_CHECK_EQ(parsed.schema_version, hydro::settings::kSchemaVersion);
  HYDRO_CHECK_EQ(static_cast<int>(parsed.light_on.hour), 6);
  HYDRO_CHECK_EQ(static_cast<int>(parsed.light_off.hour), 22);
  HYDRO_CHECK_EQ(parsed.heater_setpoint_c10, 200);
  HYDRO_CHECK_EQ(parsed.heater_hysteresis_c10, 10);
  HYDRO_CHECK_EQ(parsed.heater_min_pause_s, 300);
  HYDRO_CHECK_EQ(parsed.pump_pwm_level, 4095);
  HYDRO_CHECK_EQ(parsed.pump_pwm_freq_hz, 12000);
  HYDRO_CHECK_EQ(parsed.stages[0].run_seconds, 20);
  HYDRO_CHECK_EQ(parsed.stages[2].pause_minutes, 120);
  HYDRO_CHECK_EQ(static_cast<int>(parsed.stage_mode),
                 static_cast<int>(hydro::settings::StageMode::kManual));
  HYDRO_CHECK_EQ(static_cast<int>(parsed.manual_stage), 0);
  HYDRO_CHECK_EQ(static_cast<int>(parsed.stage1_days), 10);
  HYDRO_CHECK_EQ(parsed.grow_start_year, 2026);
  HYDRO_CHECK_EQ(static_cast<int>(parsed.fan_mode),
                 static_cast<int>(hydro::settings::FanMode::kPeriodic));
  HYDRO_CHECK_EQ(parsed.fan_night_off_s, 1800);
  HYDRO_CHECK_EQ(static_cast<int>(parsed.night_end.hour), 6);
  HYDRO_CHECK_EQ(static_cast<int>(parsed.float_min_polarity),
                 static_cast<int>(hydro::settings::FloatPolarity::kActiveLow));
  HYDRO_CHECK_EQ(parsed.utc_offset_minutes, 240);
  HYDRO_CHECK_EQ(parsed.air_temperature_min_c10, 180);
  HYDRO_CHECK_EQ(parsed.air_temperature_max_c10, 280);
  HYDRO_CHECK_EQ(parsed.humidity_min_centi_percent, 4000);
  HYDRO_CHECK_EQ(parsed.humidity_max_centi_percent, 7000);
}

HYDRO_TEST(SettingsForm, Parse_defaultsRoundTrip_matchesDefaults) {
  Settings parsed{};
  FieldId failed = FieldId::kNone;
  HYDRO_CHECK(parse(validBody(), parsed, failed));
  // Тело собрано по значениям kDefaults: разбор обязан вернуть тот же набор.
  HYDRO_CHECK(parsed == hydro::settings::kDefaults);
}

HYDRO_TEST(SettingsForm, Parse_missingField_isRejected) {
  Settings parsed{};
  FieldId failed = FieldId::kNone;
  HYDRO_CHECK(!parse(withoutField(validBody(), "pump_pwm_freq_hz"), parsed, failed));
  HYDRO_CHECK_EQ(static_cast<int>(failed), static_cast<int>(FieldId::kPumpPwmFrequency));
}

HYDRO_TEST(SettingsForm, Parse_missingLastField_isRejected) {
  Settings parsed{};
  FieldId failed = FieldId::kNone;
  HYDRO_CHECK(!parse(withoutField(validBody(), "utc_offset_minutes"), parsed, failed));
  HYDRO_CHECK_EQ(static_cast<int>(failed), static_cast<int>(FieldId::kUtcOffset));
}

HYDRO_TEST(SettingsForm, Parse_nonNumericValue_isRejected) {
  Settings parsed{};
  FieldId failed = FieldId::kNone;
  HYDRO_CHECK(!parse(withField(validBody(), "heater_min_pause_s", "abc"), parsed, failed));
  HYDRO_CHECK_EQ(static_cast<int>(failed), static_cast<int>(FieldId::kHeaterMinPause));
}

HYDRO_TEST(SettingsForm, Parse_negativeUnsignedValue_isRejected) {
  Settings parsed{};
  FieldId failed = FieldId::kNone;
  HYDRO_CHECK(!parse(withField(validBody(), "pump_pwm_level", "-1"), parsed, failed));
  HYDRO_CHECK_EQ(static_cast<int>(failed), static_cast<int>(FieldId::kPumpPwmLevel));
}

HYDRO_TEST(SettingsForm, Parse_uint16Overflow_isRejected) {
  Settings parsed{};
  FieldId failed = FieldId::kNone;
  // 65536 не влезает в uint16: без проверки значение стало бы нулём и прошло бы
  // проверку диапазонов как «полив отключён».
  HYDRO_CHECK(!parse(withField(validBody(), "pump_pwm_level", "65536"), parsed, failed));
  HYDRO_CHECK_EQ(static_cast<int>(failed), static_cast<int>(FieldId::kPumpPwmLevel));
}

HYDRO_TEST(SettingsForm, Parse_timeWithoutColon_isRejected) {
  Settings parsed{};
  FieldId failed = FieldId::kNone;
  HYDRO_CHECK(!parse(withField(validBody(), "light_on", "0600"), parsed, failed));
  HYDRO_CHECK_EQ(static_cast<int>(failed), static_cast<int>(FieldId::kLightOn));
}

HYDRO_TEST(SettingsForm, Parse_shortTime_isAccepted) {
  Settings parsed{};
  FieldId failed = FieldId::kNone;
  HYDRO_CHECK(parse(withField(validBody(), "light_on", "6:5"), parsed, failed));
  HYDRO_CHECK_EQ(static_cast<int>(parsed.light_on.hour), 6);
  HYDRO_CHECK_EQ(static_cast<int>(parsed.light_on.minute), 5);
}

HYDRO_TEST(SettingsForm, Parse_setpointWithOneDecimal_isConverted) {
  Settings parsed{};
  FieldId failed = FieldId::kNone;
  HYDRO_CHECK(parse(withField(validBody(), "heater_setpoint_c", "23.5"), parsed, failed));
  HYDRO_CHECK_EQ(parsed.heater_setpoint_c10, 235);
}

HYDRO_TEST(SettingsForm, Parse_setpointWithoutFraction_isConverted) {
  Settings parsed{};
  FieldId failed = FieldId::kNone;
  HYDRO_CHECK(parse(withField(validBody(), "heater_setpoint_c", "21"), parsed, failed));
  HYDRO_CHECK_EQ(parsed.heater_setpoint_c10, 210);
}

HYDRO_TEST(SettingsForm, Parse_twoFractionDigits_isRejected) {
  Settings parsed{};
  FieldId failed = FieldId::kNone;
  HYDRO_CHECK(!parse(withField(validBody(), "heater_setpoint_c", "20.05"), parsed, failed));
  HYDRO_CHECK_EQ(static_cast<int>(failed), static_cast<int>(FieldId::kHeaterSetpoint));
}
HYDRO_TEST(SettingsForm, Parse_unknownEnumToken_isRejected) {
  Settings parsed{};
  FieldId failed = FieldId::kNone;
  HYDRO_CHECK(!parse(withField(validBody(), "fan_mode", "sometimes"), parsed, failed));
  HYDRO_CHECK_EQ(static_cast<int>(failed), static_cast<int>(FieldId::kFanMode));
}

HYDRO_TEST(SettingsForm, Parse_calendarMode_isAccepted) {
  Settings parsed{};
  FieldId failed = FieldId::kNone;
  HYDRO_CHECK(parse(withField(validBody(), "stage_mode", "calendar"), parsed, failed));
  HYDRO_CHECK_EQ(static_cast<int>(parsed.stage_mode),
                 static_cast<int>(hydro::settings::StageMode::kCalendar));
}

HYDRO_TEST(SettingsForm, Parse_manualStageIsOneBasedOnPage) {
  Settings parsed{};
  FieldId failed = FieldId::kNone;
  HYDRO_CHECK(parse(withField(validBody(), "manual_stage", "3"), parsed, failed));
  HYDRO_CHECK_EQ(static_cast<int>(parsed.manual_stage), 2);
}

HYDRO_TEST(SettingsForm, Parse_manualStageZero_isRejected) {
  Settings parsed{};
  FieldId failed = FieldId::kNone;
  HYDRO_CHECK(!parse(withField(validBody(), "manual_stage", "0"), parsed, failed));
  HYDRO_CHECK_EQ(static_cast<int>(failed), static_cast<int>(FieldId::kManualStage));
}

HYDRO_TEST(SettingsForm, Parse_dateWithWrongShape_isRejected) {
  Settings parsed{};
  FieldId failed = FieldId::kNone;
  HYDRO_CHECK(!parse(withField(validBody(), "grow_start", "01.01.2026"), parsed, failed));
  HYDRO_CHECK_EQ(static_cast<int>(failed), static_cast<int>(FieldId::kGrowStartDate));
}

HYDRO_TEST(SettingsForm, Parse_negativeUtcOffset_isAccepted) {
  Settings parsed{};
  FieldId failed = FieldId::kNone;
  HYDRO_CHECK(parse(withField(validBody(), "utc_offset_minutes", "-300"), parsed, failed));
  HYDRO_CHECK_EQ(parsed.utc_offset_minutes, -300);
}

HYDRO_TEST(SettingsForm, Parse_ampersandSeparator_isAccepted) {
  std::string body = validBody();
  for (std::size_t index = 0; index < body.size(); ++index) {
    if (body[index] == '\n') {
      body[index] = '&';
    }
  }
  Settings parsed{};
  FieldId failed = FieldId::kNone;
  HYDRO_CHECK(parse(body, parsed, failed));
  HYDRO_CHECK_EQ(parsed.pump_pwm_level, 4095);
}

HYDRO_TEST(SettingsForm, Parse_unknownKey_isIgnored) {
  Settings parsed{};
  FieldId failed = FieldId::kNone;
  HYDRO_CHECK(parse(validBody() + "unexpected_key=1\n", parsed, failed));
  HYDRO_CHECK_EQ(parsed.pump_pwm_level, 4095);
}

HYDRO_TEST(SettingsForm, Parse_emptyBody_isRejected) {
  Settings parsed{};
  FieldId failed = FieldId::kNone;
  HYDRO_CHECK(!parseSettingsForm("", 0, parsed, failed));
  HYDRO_CHECK_EQ(static_cast<int>(failed), static_cast<int>(FieldId::kSchemaVersion));
}

HYDRO_TEST(SettingsForm, Parse_nullBody_isRejected) {
  Settings parsed{};
  FieldId failed = FieldId::kNone;
  HYDRO_CHECK(!parseSettingsForm(nullptr, 10, parsed, failed));
  HYDRO_CHECK(!(failed == FieldId::kNone));
}

HYDRO_TEST(SettingsForm, Parse_outOfRangeValue_passesParserButFailsValidation) {
  Settings parsed{};
  FieldId failed = FieldId::kNone;
  // Разбор не проверяет диапазоны: это делает settings::validate().
  HYDRO_CHECK(parse(withField(validBody(), "heater_min_pause_s", "5"), parsed, failed));
  HYDRO_CHECK_EQ(parsed.heater_min_pause_s, 5);
  HYDRO_CHECK(!hydro::settings::validate(parsed).ok());
  HYDRO_CHECK_EQ(static_cast<int>(hydro::settings::validate(parsed).field),
                 static_cast<int>(FieldId::kHeaterMinPause));
}

HYDRO_TEST(SettingsForm, FormFieldName_knownField_returnsKey) {
  HYDRO_CHECK_STREQ(formFieldName(FieldId::kLightOn), "light_on");
  HYDRO_CHECK_STREQ(formFieldName(FieldId::kUtcOffset), "utc_offset_minutes");
}

HYDRO_TEST(SettingsForm, FormFieldName_unknownField_returnsUnknown) {
  HYDRO_CHECK_STREQ(formFieldName(FieldId::kNone), "unknown");
}