#include "hydro/web/diagnostics_page.hpp"

#include <cstdio>
#include <cstring>

#include "test_framework.h"

namespace {

using hydro::pump::PumpPhase;
using hydro::sensors::TempStatus;
using hydro::settings::FanMode;
using hydro::web::formatDiagnosticsPage;
using hydro::web::kDiagnosticsPageCapacity;
using hydro::web::StatusSnapshot;

bool contains(const char* text, const char* fragment) {
  return std::strstr(text, fragment) != nullptr;
}

/// @brief Снимок, по которому видно, что значения попали в HTML.
StatusSnapshot makeSnapshot() {
  StatusSnapshot snapshot{};
  std::snprintf(snapshot.firmware, sizeof(snapshot.firmware), "0.1.0");
  std::snprintf(snapshot.web_version, sizeof(snapshot.web_version), "0.2.0");
  snapshot.uptime_ms = 3725000;  // 1 ч 2 мин.
  snapshot.heap_free = 210000;
  snapshot.heap_min_free = 180000;

  snapshot.time_reliable = true;
  snapshot.year = 2026;
  snapshot.month = 11;
  snapshot.day = 20;
  snapshot.hour = 12;
  snapshot.minute = 34;
  snapshot.second = 56;

  // Время источника и последняя сетевая сверка: RTC отстал на 4 секунды.
  snapshot.has_rtc_time = true;
  snapshot.rtc_time_valid = true;
  snapshot.rtc_year = 2026;
  snapshot.rtc_month = 11;
  snapshot.rtc_day = 20;
  snapshot.rtc_hour = 12;
  snapshot.rtc_minute = 34;
  snapshot.rtc_second = 52;
  snapshot.has_network_time = true;
  snapshot.net_year = 2026;
  snapshot.net_month = 11;
  snapshot.net_day = 20;
  snapshot.net_hour = 12;
  snapshot.net_minute = 34;
  snapshot.net_second = 56;
  snapshot.time_delta_seconds = 4;
  snapshot.time_current_delta_seconds = 1;
  snapshot.time_syncs = 2;

  snapshot.temperature_status = TempStatus::kOk;
  snapshot.temperature_c10 = 234;
  snapshot.climate_status = hydro::sensors::ClimateStatus::kOk;
  snapshot.climate_present = true;
  snapshot.climate_temperature_c10 = 247;
  snapshot.climate_humidity_centi_percent = 5834;
  snapshot.water_quality.ph_present = true;
  snapshot.water_quality.ph_status = hydro::sensors::WaterQualityStatus::kOk;
  snapshot.water_quality.ph_milli = 7125;
  snapshot.water_quality.tds_present = true;
  snapshot.water_quality.tds_status = hydro::sensors::WaterQualityStatus::kOk;
  snapshot.water_quality.tds_ppm = 1250;
  snapshot.water_quality.tds_ec_milli_mscm = 2500;
  snapshot.i2c_mask = 0x0F;
  snapshot.i2c_polls = 12;

  snapshot.load_light = true;
  snapshot.load_pump_pwm = 2048;
  snapshot.load_compressor = true;

  snapshot.stage = 1;
  snapshot.stage_day = 5;
  snapshot.water_window_open = true;
  snapshot.pump_phase = PumpPhase::kPaused;
  snapshot.pump_remaining_ms = 130000;
  snapshot.pump_starts_total = 3;
  snapshot.pump_starts_window = 1;
  snapshot.pump_starts_today = 2;
  snapshot.heater_on_elapsed_ms = 90000;  // работает 1 мин 30 с
  snapshot.heater_on_total_ms = 3725000;  // всего 1 ч 2 мин
  snapshot.heater_on_count = 4;
  snapshot.heater_min_pause_s = 300;
  snapshot.fan_mode = FanMode::kPeriodic;
  snapshot.fan_phase_total_ms = 180000;
  snapshot.fan_phase_elapsed_ms = 60000;
  snapshot.fan_phase_remaining_ms = 120000;
  snapshot.fan_on_seconds = 60;
  snapshot.fan_off_seconds = 180;

  snapshot.pump_allowed = true;
  snapshot.heater_allowed = true;
  snapshot.watering_allowed = true;

  snapshot.wifi_connected = true;
  std::snprintf(snapshot.ip, sizeof(snapshot.ip), "192.168.1.173");
  std::snprintf(snapshot.ssid, sizeof(snapshot.ssid), "Backup24");
  snapshot.wifi_rssi = -62;
  snapshot.link_disconnects = 2;
  snapshot.link_longest_outage_ms = 9000;

  snapshot.log_accepted = 123;
  snapshot.log_dropped = 4;
  return snapshot;
}

/// @brief Снимок с максимальными значениями и всеми авариями.
StatusSnapshot makeWorstCaseSnapshot() {
  StatusSnapshot snapshot{};
  std::snprintf(snapshot.firmware, sizeof(snapshot.firmware), "99.99.99");
  snapshot.uptime_ms = 0xFFFFFFFFu;
  snapshot.heap_free = 0xFFFFFFFFu;
  snapshot.heap_min_free = 0xFFFFFFFFu;
  snapshot.time_reliable = false;
  snapshot.year = 2100;
  snapshot.month = 12;
  snapshot.day = 31;
  snapshot.hour = 23;
  snapshot.minute = 59;
  snapshot.second = 59;
  snapshot.temperature_status = TempStatus::kDisconnected;
  snapshot.temperature_c10 = -32768;
  snapshot.temperature_updates = 0xFFFFFFFFu;
  snapshot.i2c_mask = 0x0F;
  snapshot.i2c_critical = true;
  snapshot.i2c_polls = 0xFFFFFFFFu;
  snapshot.load_pump_pwm = 4095;
  snapshot.stage = 255;
  snapshot.stage_day = 65535;
  snapshot.pump_phase = PumpPhase::kRunning;
  snapshot.pump_held = true;
  snapshot.pump_starts_total = 0xFFFFFFFFu;
  snapshot.pump_starts_window = 0xFFFFFFFFu;
  snapshot.pump_remaining_ms = 0xFFFFFFFFu;
  snapshot.alarm_low_level = true;
  snapshot.overflow = true;
  snapshot.loads_safe_required = true;
  snapshot.wifi_connected = true;
  snapshot.wifi_rssi = -32768;
  std::snprintf(snapshot.ip, sizeof(snapshot.ip), "255.255.255.255");
  std::snprintf(snapshot.ssid, sizeof(snapshot.ssid), "AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA");
  snapshot.link_disconnects = 0xFFFFFFFFu;
  snapshot.link_longest_outage_ms = 0xFFFFFFFFu;
  snapshot.log_accepted = 0xFFFFFFFFu;
  snapshot.log_dropped = 0xFFFFFFFFu;
  snapshot.log_suppressed = 0xFFFFFFFFu;
  snapshot.web_requests = 0xFFFFFFFFu;
  snapshot.web_truncated = 0xFFFFFFFFu;
  return snapshot;
}

}  // namespace

HYDRO_TEST(DiagnosticsPage, Format_page_hasUtf8AndRussianTitle) {
  char buffer[kDiagnosticsPageCapacity] = {};
  size_t length = 0;
  HYDRO_CHECK(formatDiagnosticsPage(makeSnapshot(), buffer, sizeof(buffer), length));
  HYDRO_CHECK(contains(buffer, "<meta charset=\"utf-8\">"));
  HYDRO_CHECK(contains(buffer, "<html lang=\"ru\">"));
  HYDRO_CHECK(contains(buffer, "Гидропоника"));
}

HYDRO_TEST(DiagnosticsPage, Format_page_hasWaterQualityDiagnostics) {
  char buffer[kDiagnosticsPageCapacity] = {};
  size_t length = 0;
  HYDRO_CHECK(formatDiagnosticsPage(makeSnapshot(), buffer, sizeof(buffer), length));
  HYDRO_CHECK(contains(buffer, "Качество воды · pH и TDS"));
  HYDRO_CHECK(contains(buffer, "pH: текущее"));
  HYDRO_CHECK(contains(buffer, "TDS: PPM по шкале 500"));
}

HYDRO_TEST(DiagnosticsPage, Format_page_hasNoExternalResources) {
  char buffer[kDiagnosticsPageCapacity] = {};
  size_t length = 0;
  HYDRO_CHECK(formatDiagnosticsPage(makeSnapshot(), buffer, sizeof(buffer), length));
  // Страница обязана работать без интернета (AGENTS.md §10.5).
  HYDRO_CHECK(!contains(buffer, "http://"));
  HYDRO_CHECK(!contains(buffer, "https://"));
  HYDRO_CHECK(!contains(buffer, "<link"));
}

HYDRO_TEST(DiagnosticsPage, Format_page_hasDiagnosticsNavigationAndTitle) {
  char buffer[kDiagnosticsPageCapacity] = {};
  size_t length = 0;
  HYDRO_CHECK(formatDiagnosticsPage(makeSnapshot(), buffer, sizeof(buffer), length));
  HYDRO_CHECK(contains(buffer, "<title>Гидропоника — диагностика</title>"));
  HYDRO_CHECK(contains(buffer, "прошивка 0.1.0 · веб 0.2.0"));
  HYDRO_CHECK(contains(buffer, "href=\"/diagnostics\">Диагностика</a>"));
}

HYDRO_TEST(DiagnosticsPage, Format_pageShowsTemperatureGraceFieldAndPollingBinding) {
  StatusSnapshot snapshot = makeSnapshot();
  snapshot.temperature_suspect = true;
  snapshot.temperature_grace_remaining_ms = 9u * 60u * 1000u + 12000u;

  char buffer[kDiagnosticsPageCapacity] = {};
  size_t length = 0;
  HYDRO_CHECK(formatDiagnosticsPage(snapshot, buffer, sizeof(buffer), length));
  HYDRO_CHECK(contains(buffer, "id=\"v-temp-grace\""));
  HYDRO_CHECK(contains(buffer,
                       "text('v-temp-grace',j.temperature.suspect?duration(j.temperature.grace_"
                       "remaining_ms):'нет')"));
}

HYDRO_TEST(DiagnosticsPage, Format_page_showsTimeTemperatureAndIp) {
  char buffer[kDiagnosticsPageCapacity] = {};
  size_t length = 0;
  HYDRO_CHECK(formatDiagnosticsPage(makeSnapshot(), buffer, sizeof(buffer), length));
  HYDRO_CHECK(contains(buffer, "2026-11-20 12:34:56"));
  HYDRO_CHECK(contains(buffer, "23.4 °C"));
  HYDRO_CHECK(contains(buffer, "24.7 °C"));
  HYDRO_CHECK(contains(buffer, "58.34 %"));
  HYDRO_CHECK(contains(buffer, "192.168.1.173"));
  HYDRO_CHECK(contains(buffer, "Backup24"));
  HYDRO_CHECK(contains(buffer, "-62 дБм"));
}

HYDRO_TEST(DiagnosticsPage, Format_reliableTime_marksOk) {
  char buffer[kDiagnosticsPageCapacity] = {};
  size_t length = 0;
  HYDRO_CHECK(formatDiagnosticsPage(makeSnapshot(), buffer, sizeof(buffer), length));
  HYDRO_CHECK(contains(buffer, "class=\"ok\">достоверно</dd>"));
}

HYDRO_TEST(DiagnosticsPage, Format_timeShowsCurrentAndHistoricalDeltasSeparately) {
  StatusSnapshot snapshot = makeSnapshot();
  snapshot.time_current_delta_seconds = 1;
  snapshot.time_delta_seconds = -220924800;

  char buffer[kDiagnosticsPageCapacity] = {};
  size_t length = 0;
  HYDRO_CHECK(formatDiagnosticsPage(snapshot, buffer, sizeof(buffer), length));
  HYDRO_CHECK(contains(buffer, "Текущее отклонение RTC"));
  HYDRO_CHECK(contains(buffer, "+1 с · сверок 2"));
  HYDRO_CHECK(contains(buffer, "Коррекция при последней сверке"));
  HYDRO_CHECK(contains(buffer, "-220924800 с"));
}

HYDRO_TEST(DiagnosticsPage, Format_unreliableTime_isMarkedBad) {
  StatusSnapshot snapshot = makeSnapshot();
  snapshot.time_reliable = false;

  char buffer[kDiagnosticsPageCapacity] = {};
  size_t length = 0;
  HYDRO_CHECK(formatDiagnosticsPage(snapshot, buffer, sizeof(buffer), length));
  HYDRO_CHECK(contains(buffer, "class=\"bad\">недостоверно</dd>"));
}

HYDRO_TEST(DiagnosticsPage, Format_withoutAlarm_hidesBanner) {
  char buffer[kDiagnosticsPageCapacity] = {};
  size_t length = 0;
  HYDRO_CHECK(formatDiagnosticsPage(makeSnapshot(), buffer, sizeof(buffer), length));
  HYDRO_CHECK(contains(buffer, "<div id=\"alarm\" class=\"alarm\" hidden>"));
}

HYDRO_TEST(DiagnosticsPage, Format_lowLevelAlarm_showsAlarmText) {
  StatusSnapshot snapshot = makeSnapshot();
  snapshot.alarm_low_level = true;
  snapshot.pump_allowed = false;

  char buffer[kDiagnosticsPageCapacity] = {};
  size_t length = 0;
  HYDRO_CHECK(formatDiagnosticsPage(snapshot, buffer, sizeof(buffer), length));
  HYDRO_CHECK(contains(buffer, "АВАРИЯ: низкий уровень жидкости"));
  HYDRO_CHECK(!contains(buffer, "class=\"alarm\" hidden"));
}

HYDRO_TEST(DiagnosticsPage, Format_overflowAlarm_showsInformationalText) {
  StatusSnapshot snapshot = makeSnapshot();
  snapshot.overflow = true;

  char buffer[kDiagnosticsPageCapacity] = {};
  size_t length = 0;
  HYDRO_CHECK(formatDiagnosticsPage(snapshot, buffer, sizeof(buffer), length));
  HYDRO_CHECK(contains(buffer, "Перелив: сработал поплавок максимума"));
}

HYDRO_TEST(DiagnosticsPage, Format_floats_showsRawLevelAndInterpretation) {
  StatusSnapshot snapshot = makeSnapshot();
  snapshot.float_min_raw_high = false;
  snapshot.float_min_triggered = true;

  char buffer[kDiagnosticsPageCapacity] = {};
  size_t length = 0;
  HYDRO_CHECK(formatDiagnosticsPage(snapshot, buffer, sizeof(buffer), length));
  HYDRO_CHECK(contains(buffer, "v-float-min-raw"));
  HYDRO_CHECK(contains(buffer, "низкий → сработал"));
  HYDRO_CHECK(contains(buffer, "Минимум (GPIO32)"));
}

HYDRO_TEST(DiagnosticsPage, Format_activeHighFloat_showsPolarityText) {
  StatusSnapshot snapshot = makeSnapshot();
  snapshot.float_min_active_high = true;

  char buffer[kDiagnosticsPageCapacity] = {};
  size_t length = 0;
  HYDRO_CHECK(formatDiagnosticsPage(snapshot, buffer, sizeof(buffer), length));
  HYDRO_CHECK(contains(buffer, "мин HIGH, макс LOW"));
}

HYDRO_TEST(DiagnosticsPage, Format_i2cCritical_showsModuleText) {
  StatusSnapshot snapshot = makeSnapshot();
  snapshot.i2c_critical = true;

  char buffer[kDiagnosticsPageCapacity] = {};
  size_t length = 0;
  HYDRO_CHECK(formatDiagnosticsPage(snapshot, buffer, sizeof(buffer), length));
  HYDRO_CHECK(contains(buffer, "Потерян модуль нагрузок 0x09 или 0x10"));
}

HYDRO_TEST(DiagnosticsPage, Format_page_pollsStatusEverySecond) {
  char buffer[kDiagnosticsPageCapacity] = {};
  size_t length = 0;
  HYDRO_CHECK(formatDiagnosticsPage(makeSnapshot(), buffer, sizeof(buffer), length));
  HYDRO_CHECK(contains(buffer, "POLL_MS=1000"));
  HYDRO_CHECK(contains(buffer, "/api/status"));
}

HYDRO_TEST(DiagnosticsPage, Format_pumpPwm_showsPercent) {
  char buffer[kDiagnosticsPageCapacity] = {};
  size_t length = 0;
  HYDRO_CHECK(formatDiagnosticsPage(makeSnapshot(), buffer, sizeof(buffer), length));
  HYDRO_CHECK(contains(buffer, "2048 из 4095 (50 %)"));
}

HYDRO_TEST(DiagnosticsPage, Format_zeroPumpPwm_saysOff) {
  StatusSnapshot snapshot = makeSnapshot();
  snapshot.load_pump_pwm = 0;

  char buffer[kDiagnosticsPageCapacity] = {};
  size_t length = 0;
  HYDRO_CHECK(formatDiagnosticsPage(snapshot, buffer, sizeof(buffer), length));
  HYDRO_CHECK(contains(buffer, "id=\"v-load-pump\">выключен</dd>"));
}

HYDRO_TEST(DiagnosticsPage, Format_missingModule_reportsUnknownLoadState) {
  StatusSnapshot snapshot = makeSnapshot();
  snapshot.i2c_mask = 0x00;  // Ни один модуль не отвечает.
  snapshot.load_compressor = true;

  char buffer[kDiagnosticsPageCapacity] = {};
  size_t length = 0;
  HYDRO_CHECK(formatDiagnosticsPage(snapshot, buffer, sizeof(buffer), length));
  // Состояние нагрузки по команде не выводится: модуля нет — состояние неизвестно.
  HYDRO_CHECK(contains(buffer, "id=\"v-load-compressor\" class=\"bad\">неизвестно</dd>"));
  HYDRO_CHECK(contains(buffer, "id=\"v-load-pump\" class=\"bad\">неизвестно</dd>"));
}

HYDRO_TEST(DiagnosticsPage, Format_unreliableTime_showsDash) {
  StatusSnapshot snapshot = makeSnapshot();
  snapshot.time_reliable = false;

  char buffer[kDiagnosticsPageCapacity] = {};
  size_t length = 0;
  HYDRO_CHECK(formatDiagnosticsPage(snapshot, buffer, sizeof(buffer), length));
  HYDRO_CHECK(contains(buffer, "id=\"v-time\">—</dd>"));
}

HYDRO_TEST(DiagnosticsPage, Format_smallBuffer_returnsFalseAndTerminates) {
  char buffer[64] = {};
  size_t length = 0;
  HYDRO_CHECK(!formatDiagnosticsPage(makeSnapshot(), buffer, sizeof(buffer), length));
  HYDRO_CHECK_EQ(buffer[sizeof(buffer) - 1], 0);
}

HYDRO_TEST(DiagnosticsPage, Format_page_endsWithClosingHtml) {
  char buffer[kDiagnosticsPageCapacity] = {};
  size_t length = 0;
  HYDRO_CHECK(formatDiagnosticsPage(makeSnapshot(), buffer, sizeof(buffer), length));
  HYDRO_CHECK(length > 10);
  HYDRO_CHECK_EQ(std::strncmp(buffer + length - 8, "</html>\n", 8), 0);
}

HYDRO_TEST(DiagnosticsPage, Format_worstCase_fitsDocumentedCapacity) {
  char buffer[kDiagnosticsPageCapacity] = {};
  size_t length = 0;
  HYDRO_CHECK(formatDiagnosticsPage(makeWorstCaseSnapshot(), buffer, sizeof(buffer), length));
  HYDRO_CHECK(length < kDiagnosticsPageCapacity);
}

/// @brief Замороженный удержанием цикл виден на странице отдельной строкой.
///
/// @details Иначе оператор видел бы «пауза» с неизменным остатком и не понимал,
/// что таймер стоит из-за удержания после сбоя.
HYDRO_TEST(DiagnosticsPage, Format_pumpHeld_isShownAsRow) {
  char frozen_buffer[kDiagnosticsPageCapacity] = {};
  size_t frozen_length = 0;
  HYDRO_CHECK(formatDiagnosticsPage(makeWorstCaseSnapshot(), frozen_buffer, sizeof(frozen_buffer),
                                    frozen_length));
  HYDRO_CHECK(contains(frozen_buffer, "v-pump-held"));
  HYDRO_CHECK(contains(frozen_buffer, "Полив заморожен"));

  // Без удержания строки нет: монитор не должен пугать лишним. Проверяется
  // разметка строки, а не её id: id встречается в скрипте страницы всегда.
  // Буфер отдельный — хвост длинной страницы иначе остался бы в памяти.
  char idle_buffer[kDiagnosticsPageCapacity] = {};
  size_t idle_length = 0;
  HYDRO_CHECK(formatDiagnosticsPage(makeSnapshot(), idle_buffer, sizeof(idle_buffer), idle_length));
  HYDRO_CHECK(!contains(idle_buffer, "<dt>Полив заморожен</dt>"));
}
HYDRO_TEST(DiagnosticsPage, Format_page_showsRtcAndNetworkTime) {
  char buffer[kDiagnosticsPageCapacity] = {};
  size_t length = 0;
  HYDRO_CHECK(formatDiagnosticsPage(makeSnapshot(), buffer, sizeof(buffer), length));

  HYDRO_CHECK(contains(buffer, "Часы RTC"));
  HYDRO_CHECK(contains(buffer, "2026-11-20 12:34:52"));
  HYDRO_CHECK(contains(buffer, "Сеть (NTP)"));
  HYDRO_CHECK(contains(buffer, "+4 с"));
}

HYDRO_TEST(DiagnosticsPage, Format_page_showsHeaterAndFanTimers) {
  char buffer[kDiagnosticsPageCapacity] = {};
  size_t length = 0;
  HYDRO_CHECK(formatDiagnosticsPage(makeSnapshot(), buffer, sizeof(buffer), length));

  HYDRO_CHECK(contains(buffer, "Работает"));
  HYDRO_CHECK(contains(buffer, "1 мин 30 с"));
  HYDRO_CHECK(contains(buffer, "Нагревал всего"));
  HYDRO_CHECK(contains(buffer, "4 вкл"));
  HYDRO_CHECK(contains(buffer, "Фаза вент."));
  HYDRO_CHECK(contains(buffer, "2 мин 0 с"));
}

HYDRO_TEST(DiagnosticsPage, Format_withoutRtcValue_showsNoData) {
  StatusSnapshot snapshot = makeSnapshot();
  snapshot.has_rtc_time = false;

  char buffer[kDiagnosticsPageCapacity] = {};
  size_t length = 0;
  HYDRO_CHECK(formatDiagnosticsPage(snapshot, buffer, sizeof(buffer), length));
  HYDRO_CHECK(contains(buffer, "нет данных"));
}
/// @brief Карантин часов виден на странице: баннер и остаток до остановки.
HYDRO_TEST(DiagnosticsPage, Format_clockSuspect_showsWarning) {
  StatusSnapshot snapshot = makeSnapshot();
  snapshot.time_suspect = true;
  snapshot.time_grace_remaining_ms = 5u * 60000u;

  char buffer[kDiagnosticsPageCapacity] = {};
  size_t length = 0;
  HYDRO_CHECK(formatDiagnosticsPage(snapshot, buffer, sizeof(buffer), length));
  HYDRO_CHECK(contains(buffer, "Часы не отвечают"));
  HYDRO_CHECK(contains(buffer, "v-time-grace"));
  HYDRO_CHECK(contains(buffer, "часы молчат, карантин"));
}

/// @brief NTP-фолбэк явно виден на странице, пока расписания ещё работают.
HYDRO_TEST(DiagnosticsPage, Format_networkFallback_showsWarning) {
  StatusSnapshot snapshot = makeSnapshot();
  snapshot.time_suspect = true;
  snapshot.time_network_fallback = true;
  snapshot.time_grace_remaining_ms = 30u * 60000u;

  char buffer[kDiagnosticsPageCapacity] = {};
  size_t length = 0;
  HYDRO_CHECK(formatDiagnosticsPage(snapshot, buffer, sizeof(buffer), length));
  HYDRO_CHECK(contains(buffer, "работает по NTP-резерву"));
  HYDRO_CHECK(contains(buffer, "До остановки автоматики"));
}

/// @brief Недостоверное время: на странице прямо сказано, что расписания стоят.
HYDRO_TEST(DiagnosticsPage, Format_clockUnreliable_showsWarning) {
  StatusSnapshot snapshot = makeSnapshot();
  snapshot.time_reliable = false;

  char buffer[kDiagnosticsPageCapacity] = {};
  size_t length = 0;
  HYDRO_CHECK(formatDiagnosticsPage(snapshot, buffer, sizeof(buffer), length));
  HYDRO_CHECK(contains(buffer, "Время недостоверно: автополив и расписания остановлены"));
}
