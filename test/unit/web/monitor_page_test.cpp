#include "hydro/web/monitor_page.hpp"

#include <cstdio>
#include <cstring>

#include "test_framework.h"

namespace {

using hydro::pump::PumpPhase;
using hydro::sensors::TempStatus;
using hydro::web::formatMonitorPage;
using hydro::web::kMonitorPageCapacity;
using hydro::web::StatusSnapshot;

bool contains(const char* text, const char* fragment) {
  return std::strstr(text, fragment) != nullptr;
}

StatusSnapshot makeSnapshot() {
  StatusSnapshot snapshot{};
  std::snprintf(snapshot.firmware, sizeof(snapshot.firmware), "0.1.0");
  std::snprintf(snapshot.web_version, sizeof(snapshot.web_version), "0.2.0");
  snapshot.uptime_ms = 3725000;
  snapshot.time_reliable = true;
  snapshot.year = 2026;
  snapshot.month = 11;
  snapshot.day = 20;
  snapshot.hour = 12;
  snapshot.minute = 34;
  snapshot.second = 56;
  snapshot.temperature_status = TempStatus::kOk;
  snapshot.temperature_c10 = 234;
  snapshot.climate_status = hydro::sensors::ClimateStatus::kOk;
  snapshot.climate_present = true;
  snapshot.climate_temperature_c10 = 247;
  snapshot.climate_humidity_centi_percent = 5834;
  snapshot.water_quality.ph_status = hydro::sensors::WaterQualityStatus::kOk;
  snapshot.water_quality.ph_milli = 7125;
  snapshot.water_quality.tds_status = hydro::sensors::WaterQualityStatus::kOk;
  snapshot.water_quality.tds_ppm = 1250;
  snapshot.i2c_mask = 0x0F;
  snapshot.load_light = true;
  snapshot.load_heater = false;
  snapshot.load_fans = true;
  snapshot.load_compressor = true;
  snapshot.load_pump_pwm = 2048;
  snapshot.stage = 1;
  snapshot.stage_day = 5;
  snapshot.calendar_used = true;
  snapshot.water_window_open = true;
  snapshot.pump_phase = PumpPhase::kPaused;
  snapshot.pump_remaining_ms = 130000;
  snapshot.pump_elapsed_ms = 10000;
  snapshot.pump_run_seconds = 30;
  snapshot.pump_pause_minutes = 5;
  snapshot.pump_allowed = true;
  snapshot.heater_allowed = true;
  snapshot.watering_allowed = true;
  snapshot.wifi_connected = true;
  std::snprintf(snapshot.ip, sizeof(snapshot.ip), "192.168.1.173");
  snapshot.float_min_triggered = false;
  snapshot.float_max_triggered = false;
  return snapshot;
}

}  // namespace

HYDRO_TEST(MonitorPage, Format_page_hasOperatorSectionsAndNavigation) {
  char buffer[kMonitorPageCapacity] = {};
  size_t length = 0;
  HYDRO_CHECK(formatMonitorPage(makeSnapshot(), buffer, sizeof(buffer), length));
  HYDRO_CHECK(contains(buffer, "<title>Гидропоника — монитор</title>"));
  HYDRO_CHECK(contains(buffer, "прошивка 0.1.0 · веб 0.2.0"));
  HYDRO_CHECK(contains(buffer, "href=\"/diagnostics\">Диагностика</a>"));
  HYDRO_CHECK(contains(buffer, "Датчики"));
  HYDRO_CHECK(contains(buffer, "Стадия и полив"));
  HYDRO_CHECK(contains(buffer, "Модули I²C"));
  HYDRO_CHECK(contains(buffer, "Нагрузки"));
  HYDRO_CHECK(contains(buffer, "Защита"));
}

HYDRO_TEST(MonitorPage, Format_i2cModules_showAddressAndState) {
  StatusSnapshot snapshot = makeSnapshot();
  snapshot.i2c_mask = 0x05;

  char buffer[kMonitorPageCapacity] = {};
  size_t length = 0;
  HYDRO_CHECK(formatMonitorPage(snapshot, buffer, sizeof(buffer), length));
  HYDRO_CHECK(contains(buffer, "Модуль освещения 0x08"));
  HYDRO_CHECK(contains(buffer, "Модуль нагрева/компрессора 0x09"));
  HYDRO_CHECK(contains(buffer, "Модуль вентиляторов/насоса 0x10"));
  HYDRO_CHECK(contains(buffer, "Часы RTC DS1307 0x68"));
  HYDRO_CHECK(contains(buffer, "доступен"));
  HYDRO_CHECK(contains(buffer, "не найден"));
}

HYDRO_TEST(MonitorPage, Format_i2cModules_areSeparateFromLoads) {
  char buffer[kMonitorPageCapacity] = {};
  size_t length = 0;
  HYDRO_CHECK(formatMonitorPage(makeSnapshot(), buffer, sizeof(buffer), length));
  const char* i2c = std::strstr(buffer, "<h2>Модули I²C</h2>");
  const char* loads = std::strstr(buffer, "<h2>Нагрузки</h2>");
  HYDRO_CHECK(i2c != nullptr);
  HYDRO_CHECK(loads != nullptr);
  HYDRO_CHECK(i2c < loads);
  HYDRO_CHECK(std::strstr(i2c, "насоса") != nullptr);
  const char* load_id = std::strstr(i2c, "v-load-");
  HYDRO_CHECK(load_id == nullptr || load_id >= loads);
}

HYDRO_TEST(MonitorPage, Format_page_movesTechnicalFieldsToDiagnostics) {
  char buffer[kMonitorPageCapacity] = {};
  size_t length = 0;
  HYDRO_CHECK(formatMonitorPage(makeSnapshot(), buffer, sizeof(buffer), length));
  HYDRO_CHECK(!contains(buffer, "Скрэтпад"));
  HYDRO_CHECK(!contains(buffer, "Свободная память"));
  HYDRO_CHECK(!contains(buffer, "Потери связи"));
  HYDRO_CHECK(contains(buffer, "23.4 °C"));
  HYDRO_CHECK(contains(buffer, "24.7 °C"));
  HYDRO_CHECK(contains(buffer, "58.34 %"));
  HYDRO_CHECK(contains(buffer, "7.125 pH"));
  HYDRO_CHECK(contains(buffer, "1250 ppm"));
  HYDRO_CHECK(contains(buffer, "192.168.1.173"));
}

HYDRO_TEST(MonitorPage, Format_lowLevelAlarm_remainsVisible) {
  StatusSnapshot snapshot = makeSnapshot();
  snapshot.alarm_low_level = true;
  snapshot.pump_allowed = false;

  char buffer[kMonitorPageCapacity] = {};
  size_t length = 0;
  HYDRO_CHECK(formatMonitorPage(snapshot, buffer, sizeof(buffer), length));
  HYDRO_CHECK(contains(buffer, "АВАРИЯ: низкий уровень жидкости"));
  HYDRO_CHECK(contains(buffer, "защёлкнута"));
}

HYDRO_TEST(MonitorPage, Format_smallBuffer_returnsFalseAndTerminates) {
  char buffer[64] = {};
  size_t length = 0;
  HYDRO_CHECK(!formatMonitorPage(makeSnapshot(), buffer, sizeof(buffer), length));
  HYDRO_CHECK_EQ(buffer[sizeof(buffer) - 1], 0);
}

HYDRO_TEST(MonitorPage, Format_page_endsWithClosingHtml) {
  char buffer[kMonitorPageCapacity] = {};
  size_t length = 0;
  HYDRO_CHECK(formatMonitorPage(makeSnapshot(), buffer, sizeof(buffer), length));
  HYDRO_CHECK(length > 10);
  HYDRO_CHECK_EQ(std::strncmp(buffer + length - 8, "</html>\n", 8), 0);
}