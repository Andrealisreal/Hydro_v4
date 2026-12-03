#include "hydro/web/settings_page.hpp"

#include <cstdio>
#include <cstring>
#include <string>

#include "hydro/web/settings_form.hpp"
#include "test_framework.h"

namespace {

using hydro::settings::Settings;
using hydro::web::formatSettingsPage;
using hydro::web::kSettingsPageCapacity;
using hydro::web::parseSettingsForm;
using hydro::web::StatusSnapshot;

bool contains(const char* text, const char* fragment) {
  return std::strstr(text, fragment) != nullptr;
}

StatusSnapshot makeSnapshot() {
  StatusSnapshot snapshot{};
  std::snprintf(snapshot.firmware, sizeof(snapshot.firmware), "0.1.0");
  std::snprintf(snapshot.web_version, sizeof(snapshot.web_version), "0.2.0");
  std::snprintf(snapshot.ip, sizeof(snapshot.ip), "192.168.31.180");
  snapshot.settings = hydro::settings::kDefaults;
  return snapshot;
}

/// @brief Собрать тело формы из готовой страницы: как это сделает браузер.
///
/// @details Тест читает разметку, которую формирует страница, и отдаёт её
/// разбору. Так проверяется, что имена полей и значения совпадают: опечатка в
/// одном месте ломает круговую проверку, а не проявляется на плате.
std::string extractFormBody(const std::string& page) {
  std::string body;
  size_t position = 0;
  for (;;) {
    const size_t input = page.find("<input type=\"", position);
    const size_t select = page.find("<select name=\"", position);
    if (input == std::string::npos && select == std::string::npos) {
      break;
    }
    if (select == std::string::npos || (input != std::string::npos && input < select)) {
      const size_t name_start = page.find("name=\"", input) + 6;
      const size_t name_end = page.find('"', name_start);
      const size_t value_start = page.find("value=\"", name_end) + 7;
      const size_t value_end = page.find('"', value_start);
      body += page.substr(name_start, name_end - name_start) + "=" +
              page.substr(value_start, value_end - value_start) + "\n";
      position = value_end;
    } else {
      const size_t name_start = select + 14;
      const size_t name_end = page.find('"', name_start);
      const size_t select_end = page.find("</select>", name_end);
      const size_t selected = page.find(" selected>", name_end);
      const size_t option_start = page.rfind("<option value=\"", selected);
      const size_t value_start = option_start + 15;
      const size_t value_end = page.find('"', value_start);
      body += page.substr(name_start, name_end - name_start) + "=" +
              page.substr(value_start, value_end - value_start) + "\n";
      position = select_end;
    }
  }
  return body;
}

}  // namespace

HYDRO_TEST(SettingsPage, Format_pageRendersForm) {
  char buffer[kSettingsPageCapacity] = {};
  size_t length = 0;
  HYDRO_CHECK(formatSettingsPage(makeSnapshot(), nullptr, true, buffer, sizeof(buffer), length));
  HYDRO_CHECK(contains(buffer, "<form class=\"grid\" method=\"post\" action=\"/api/settings\""));
  HYDRO_CHECK(contains(buffer, "enctype=\"text/plain\""));
  HYDRO_CHECK(contains(buffer, "<meta charset=\"utf-8\">"));
  HYDRO_CHECK(contains(buffer, "<h1>Настройки</h1>"));
  HYDRO_CHECK(contains(buffer, "type=\"submit\""));
}

HYDRO_TEST(SettingsPage, Format_pageHasAllGroups) {
  char buffer[kSettingsPageCapacity] = {};
  size_t length = 0;
  HYDRO_CHECK(formatSettingsPage(makeSnapshot(), nullptr, true, buffer, sizeof(buffer), length));
  HYDRO_CHECK(contains(buffer, "<h2>Освещение</h2>"));
  HYDRO_CHECK(contains(buffer, "<h2>Нагрев</h2>"));
  HYDRO_CHECK(contains(buffer, "<h2>Насос</h2>"));
  HYDRO_CHECK(contains(buffer, "<h2>Окно полива</h2>"));
  HYDRO_CHECK(contains(buffer, "<h2>Стадии полива</h2>"));
  HYDRO_CHECK(contains(buffer, "<h2>Выбор стадии</h2>"));
  HYDRO_CHECK(contains(buffer, "<h2>Вентиляторы</h2>"));
  HYDRO_CHECK(contains(buffer, "<h2>Поплавки</h2>"));
  HYDRO_CHECK(contains(buffer, "<h2>Время</h2>"));
  HYDRO_CHECK(contains(buffer, "<h2>Оценка климата</h2>"));
}

HYDRO_TEST(SettingsPage, Format_pageShowsCurrentValues) {
  StatusSnapshot snapshot = makeSnapshot();
  snapshot.settings.light_on = {7, 30};
  snapshot.settings.heater_setpoint_c10 = 235;
  snapshot.settings.pump_pwm_level = 2048;

  char buffer[kSettingsPageCapacity] = {};
  size_t length = 0;
  HYDRO_CHECK(formatSettingsPage(snapshot, nullptr, true, buffer, sizeof(buffer), length));
  HYDRO_CHECK(contains(buffer, "name=\"light_on\" value=\"07:30\""));
  HYDRO_CHECK(contains(buffer, "прошивка 0.1.0 · веб 0.2.0"));
  HYDRO_CHECK(contains(buffer, "name=\"heater_setpoint_c\" value=\"23.5\""));
  HYDRO_CHECK(contains(buffer, "name=\"pump_pwm_level\" value=\"2048\""));
  HYDRO_CHECK(contains(buffer, "name=\"grow_start\" value=\"2026-01-01\""));
  HYDRO_CHECK(contains(buffer, "name=\"air_temperature_min_c\" value=\"18.0\""));
}

HYDRO_TEST(SettingsPage, Format_pageMarksSelectedOptions) {
  StatusSnapshot snapshot = makeSnapshot();
  snapshot.settings.fan_mode = hydro::settings::FanMode::kAlways;
  snapshot.settings.stage_mode = hydro::settings::StageMode::kCalendar;

  char buffer[kSettingsPageCapacity] = {};
  size_t length = 0;
  HYDRO_CHECK(formatSettingsPage(snapshot, nullptr, true, buffer, sizeof(buffer), length));
  HYDRO_CHECK(contains(buffer, "<option value=\"always\" selected>Постоянно</option>"));
  HYDRO_CHECK(contains(buffer, "<option value=\"calendar\" selected>Календарь</option>"));
  HYDRO_CHECK(!contains(buffer, "<option value=\"manual\" selected>"));
}
HYDRO_TEST(SettingsPage, Format_pageWithoutNotice_hasNoNoticeBlock) {
  char buffer[kSettingsPageCapacity] = {};
  size_t length = 0;
  HYDRO_CHECK(formatSettingsPage(makeSnapshot(), nullptr, true, buffer, sizeof(buffer), length));
  HYDRO_CHECK(!contains(buffer, "class=\"notice"));
}

HYDRO_TEST(SettingsPage, Format_pageWithSuccessNotice_marksOk) {
  char buffer[kSettingsPageCapacity] = {};
  size_t length = 0;
  HYDRO_CHECK(formatSettingsPage(makeSnapshot(), "Настройки сохранены.", true, buffer,
                                 sizeof(buffer), length));
  HYDRO_CHECK(contains(buffer, "<div class=\"notice ok\">Настройки сохранены.</div>"));
}

HYDRO_TEST(SettingsPage, Format_pageWithRejection_marksBad) {
  char buffer[kSettingsPageCapacity] = {};
  size_t length = 0;
  HYDRO_CHECK(formatSettingsPage(makeSnapshot(), "Сохранение отклонено.", false, buffer,
                                 sizeof(buffer), length));
  HYDRO_CHECK(contains(buffer, "<div class=\"notice bad\">Сохранение отклонено.</div>"));
}

HYDRO_TEST(SettingsPage, Format_alarmLatched_showsBanner) {
  StatusSnapshot snapshot = makeSnapshot();
  snapshot.alarm_low_level = true;

  char buffer[kSettingsPageCapacity] = {};
  size_t length = 0;
  HYDRO_CHECK(formatSettingsPage(snapshot, nullptr, true, buffer, sizeof(buffer), length));
  // Авария видна на всех страницах, а не только на мониторе (AGENTS.md §9.3.9).
  HYDRO_CHECK(contains(buffer, "АВАРИЯ: низкий уровень жидкости"));
}

HYDRO_TEST(SettingsPage, Format_pageDoesNotPollStatusWhileEditing) {
  StatusSnapshot snapshot = makeSnapshot();
  snapshot.water_quality.ph_status = hydro::sensors::WaterQualityStatus::kOk;
  snapshot.water_quality.ph_present = true;
  snapshot.water_quality.ph_milli = 7125;
  snapshot.water_quality.ph_stable = true;
  snapshot.water_quality.tds_status = hydro::sensors::WaterQualityStatus::kOk;
  snapshot.water_quality.tds_present = true;
  snapshot.water_quality.tds_ppm = 1250;
  snapshot.water_quality.tds_ec_milli_mscm = 2500;
  char buffer[kSettingsPageCapacity] = {};
  size_t length = 0;
  HYDRO_CHECK(formatSettingsPage(snapshot, nullptr, true, buffer, sizeof(buffer), length));
  HYDRO_CHECK(!contains(buffer, "http://"));
  HYDRO_CHECK(!contains(buffer, "https://"));
  HYDRO_CHECK(contains(buffer, "function calibrate"));
  HYDRO_CHECK(contains(buffer, "id=\"v-ph-current\">7.125 pH"));
  HYDRO_CHECK(contains(buffer, "id=\"v-ph-stable\">да</span>"));
  HYDRO_CHECK(contains(buffer, "id=\"v-tds-current\">1250 ppm · EC 2.500 мСм/см"));
  HYDRO_CHECK(!contains(buffer, "POLL_MS=1000"));
}

HYDRO_TEST(SettingsPage, Format_page_endsWithClosingHtml) {
  char buffer[kSettingsPageCapacity] = {};
  size_t length = 0;
  HYDRO_CHECK(formatSettingsPage(makeSnapshot(), nullptr, true, buffer, sizeof(buffer), length));
  HYDRO_CHECK_EQ(std::strncmp(buffer + length - 8, "</html>\n", 8), 0);
}

HYDRO_TEST(SettingsPage, Format_worstCase_fitsDocumentedCapacity) {
  StatusSnapshot snapshot = makeSnapshot();
  snapshot.settings.heater_setpoint_c10 = -32768;
  snapshot.settings.utc_offset_minutes = -32768;
  snapshot.settings.heater_min_pause_s = 65535;
  snapshot.settings.pump_pwm_level = 65535;
  snapshot.settings.pump_pwm_freq_hz = 65535;
  snapshot.settings.fan_day_on_s = 65535;
  snapshot.alarm_low_level = true;
  snapshot.i2c_critical = true;
  snapshot.overflow = true;

  char buffer[kSettingsPageCapacity] = {};
  size_t length = 0;
  HYDRO_CHECK(formatSettingsPage(snapshot,
                                 "Сохранение отклонено: часовой пояс. Проверьте значение.", false,
                                 buffer, sizeof(buffer), length));
  HYDRO_CHECK(length < kSettingsPageCapacity);
}

HYDRO_TEST(SettingsPage, FormRoundTrip_pageValuesParseBackToSameSettings) {
  // Круговая проверка: страница → тело формы → разбор → тот же набор.
  // Ловит расхождение имён полей и форматов значений между страницей и
  // разбором, которое иначе проявилось бы только на устройстве.
  Settings original = hydro::settings::kDefaults;
  original.light_on = {5, 45};
  original.heater_setpoint_c10 = 225;
  original.heater_hysteresis_c10 = 15;
  original.pump_pwm_level = 3000;
  original.stages[1].run_seconds = 45;
  original.manual_stage = 2;
  original.grow_start_year = 2027;
  original.grow_start_month = 3;
  original.grow_start_day = 15;
  original.fan_mode = hydro::settings::FanMode::kOff;
  original.float_min_polarity = hydro::settings::FloatPolarity::kActiveHigh;
  original.float_max_polarity = hydro::settings::FloatPolarity::kActiveLow;
  original.utc_offset_minutes = -180;

  StatusSnapshot snapshot = makeSnapshot();
  snapshot.settings = original;

  char buffer[kSettingsPageCapacity] = {};
  size_t length = 0;
  HYDRO_CHECK(formatSettingsPage(snapshot, nullptr, true, buffer, sizeof(buffer), length));

  const std::string body = extractFormBody(buffer);
  Settings parsed{};
  hydro::settings::FieldId failed = hydro::settings::FieldId::kNone;
  HYDRO_CHECK(parseSettingsForm(body.c_str(), body.size(), parsed, failed));
  HYDRO_CHECK(parsed == original);
}

HYDRO_TEST(SettingsPage, FieldLabel_knownField_isRussianText) {
  HYDRO_CHECK_STREQ(hydro::web::settingsFieldLabel(hydro::settings::FieldId::kLightOn),
                    "освещение: включение");
  HYDRO_CHECK_STREQ(hydro::web::settingsFieldLabel(hydro::settings::FieldId::kUtcOffset),
                    "часовой пояс");
}

HYDRO_TEST(SettingsPage, FieldRejection_containsFieldLabel) {
  char message[160] = {};
  hydro::web::formatFieldRejection(hydro::settings::FieldId::kNightWindow, message,
                                   sizeof(message));
  HYDRO_CHECK(contains(message, "границы ночи"));
  HYDRO_CHECK(contains(message, "отклонено"));
}