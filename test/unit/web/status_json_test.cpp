#include "hydro/web/status_json.hpp"

#include <cstdio>
#include <cstring>

#include "test_framework.h"

namespace {

using hydro::net::WifiState;
using hydro::pump::PumpPhase;
using hydro::sensors::TempStatus;
using hydro::settings::FanMode;
using hydro::time::TimeStatus;
using hydro::web::formatStatusJson;
using hydro::web::kStatusJsonCapacity;
using hydro::web::StatusSnapshot;

bool contains(const char* text, const char* fragment) {
  return std::strstr(text, fragment) != nullptr;
}

/// @brief Снимок с заполненными полями: время, датчики, нагрузки, сеть.
StatusSnapshot makeSnapshot() {
  StatusSnapshot snapshot{};
  std::snprintf(snapshot.firmware, sizeof(snapshot.firmware), "0.1.0");
  std::snprintf(snapshot.web_version, sizeof(snapshot.web_version), "0.2.0");
  snapshot.uptime_ms = 7200000;
  snapshot.heap_free = 210000;
  snapshot.heap_min_free = 180000;
  snapshot.reset_reason = 1;

  snapshot.time_reliable = true;
  snapshot.time_status = TimeStatus::kOk;
  snapshot.year = 2026;
  snapshot.month = 11;
  snapshot.day = 20;
  snapshot.hour = 12;
  snapshot.minute = 34;
  snapshot.second = 56;
  snapshot.utc_offset_minutes = 180;

  snapshot.temperature_status = TempStatus::kOk;
  snapshot.temperature_c10 = 234;
  snapshot.temperature_suspect = false;
  snapshot.temperature_grace_remaining_ms = 0;
  snapshot.temperature_updates = 42;
  // Скрэтпад с верным CRC: эталонная последовательность DS18B20 (+85 °C).
  const uint8_t scratchpad[9] = {0x50, 0x05, 0x4B, 0x46, 0x7F, 0xFF, 0x0C, 0x10, 0x1C};
  for (uint8_t index = 0; index < 9; ++index) {
    snapshot.temperature_scratchpad[index] = scratchpad[index];
  }
  snapshot.i2c_mask = 0x0F;
  snapshot.i2c_polls = 12;
  snapshot.climate_status = hydro::sensors::ClimateStatus::kOk;
  snapshot.climate_present = true;
  snapshot.climate_temperature_c10 = 247;
  snapshot.climate_humidity_centi_percent = 5834;
  snapshot.water_quality.ph_status = hydro::sensors::WaterQualityStatus::kOk;
  snapshot.water_quality.ph_present = true;
  snapshot.water_quality.ph_milli = 7125;
  snapshot.water_quality.tds_status = hydro::sensors::WaterQualityStatus::kOk;
  snapshot.water_quality.tds_present = true;
  snapshot.water_quality.tds_ppm = 1250;
  snapshot.water_quality.tds_module_ppm = 1248;
  snapshot.water_quality.tds_ec_milli_mscm = 2500;
  snapshot.water_quality.tds_kp_centi = 50;

  snapshot.load_light = true;
  snapshot.load_fans = true;
  snapshot.load_compressor = true;
  snapshot.load_pump_pwm = 2048;

  snapshot.stage = 1;
  snapshot.stage_day = 5;
  snapshot.calendar_used = true;
  snapshot.water_window_open = true;
  snapshot.pump_phase = PumpPhase::kPaused;
  snapshot.pump_held = false;
  snapshot.pump_starts_total = 3;
  snapshot.pump_starts_window = 1;
  snapshot.pump_remaining_ms = 90000;

  snapshot.pump_allowed = true;
  snapshot.heater_allowed = true;
  snapshot.watering_allowed = true;

  snapshot.wifi_connected = true;
  snapshot.wifi_state = WifiState::kConnected;
  snapshot.wifi_attempt = 1;
  snapshot.wifi_rssi = -62;
  std::snprintf(snapshot.ip, sizeof(snapshot.ip), "192.168.1.173");
  std::snprintf(snapshot.ssid, sizeof(snapshot.ssid), "Backup24");
  snapshot.link_connects = 1;
  snapshot.link_disconnects = 2;
  snapshot.link_last_outage_ms = 5000;
  snapshot.link_longest_outage_ms = 9000;

  snapshot.mqtt.last_connect_error = -4;
  snapshot.mqtt.last_tls_error = -0x2700;

  snapshot.log_accepted = 123;
  snapshot.log_dropped = 4;
  snapshot.log_suppressed = 7;

  snapshot.web_requests = 15;
  return snapshot;
}

/// @brief Снимок с максимальными значениями: проверка ёмкости буфера.
StatusSnapshot makeWorstCaseSnapshot() {
  StatusSnapshot snapshot{};
  std::snprintf(snapshot.firmware, sizeof(snapshot.firmware), "99.99.99");
  snapshot.uptime_ms = 0xFFFFFFFFu;
  snapshot.heap_free = 0xFFFFFFFFu;
  snapshot.heap_min_free = 0xFFFFFFFFu;
  snapshot.reset_reason = 255;

  snapshot.time_reliable = true;
  snapshot.time_status = TimeStatus::kRtcWriteFailed;
  snapshot.year = 2100;
  snapshot.month = 12;
  snapshot.day = 31;
  snapshot.hour = 23;
  snapshot.minute = 59;
  snapshot.second = 59;
  snapshot.utc_offset_minutes = -32768;
  snapshot.has_rtc_time = true;
  snapshot.rtc_time_valid = true;
  snapshot.rtc_year = 2100;
  snapshot.rtc_month = 12;
  snapshot.rtc_day = 31;
  snapshot.rtc_hour = 23;
  snapshot.rtc_minute = 59;
  snapshot.rtc_second = 59;
  snapshot.has_network_time = true;
  snapshot.net_year = 2100;
  snapshot.net_month = 12;
  snapshot.net_day = 31;
  snapshot.net_hour = 23;
  snapshot.net_minute = 59;
  snapshot.net_second = 59;
  snapshot.time_delta_seconds = -2147483647;
  snapshot.time_current_delta_seconds = 2147483647;
  snapshot.time_syncs = 0xFFFFFFFFu;
  snapshot.rtc_write_failures = 0xFFFFFFFFu;

  snapshot.temperature_status = TempStatus::kOutOfRange;
  snapshot.temperature_c10 = -32768;
  snapshot.temperature_updates = 0xFFFFFFFFu;
  snapshot.i2c_mask = 0x0F;
  snapshot.i2c_critical = true;
  snapshot.i2c_polls = 0xFFFFFFFFu;

  snapshot.load_pump_pwm = 4095;
  snapshot.load_light = true;
  snapshot.load_heater = true;
  snapshot.load_fans = true;
  snapshot.load_compressor = true;

  snapshot.stage = 255;
  snapshot.stage_day = 65535;
  snapshot.calendar_used = true;
  snapshot.water_window_open = true;
  snapshot.night = true;
  snapshot.pump_phase = PumpPhase::kRunning;
  snapshot.pump_starts_total = 0xFFFFFFFFu;
  snapshot.pump_starts_window = 0xFFFFFFFFu;
  snapshot.pump_remaining_ms = 0xFFFFFFFFu;
  snapshot.pump_elapsed_ms = 0xFFFFFFFFu;
  snapshot.pump_phase_total_ms = 0xFFFFFFFFu;
  snapshot.pump_starts_today = 0xFFFFFFFFu;
  snapshot.pump_run_seconds = 65535;
  snapshot.pump_pause_minutes = 65535;
  snapshot.heater_on_elapsed_ms = 0xFFFFFFFFu;
  snapshot.heater_on_total_ms = 0xFFFFFFFFu;
  snapshot.heater_on_count = 0xFFFFFFFFu;
  snapshot.heater_pause_remaining_ms = 0xFFFFFFFFu;
  snapshot.heater_min_pause_s = 65535;
  snapshot.fan_phase_remaining_ms = 0xFFFFFFFFu;
  snapshot.fan_phase_elapsed_ms = 0xFFFFFFFFu;
  snapshot.fan_phase_total_ms = 0xFFFFFFFFu;
  snapshot.fan_on_seconds = 65535;
  snapshot.fan_off_seconds = 65535;
  snapshot.fan_mode = FanMode::kPeriodic;

  snapshot.alarm_low_level = true;
  snapshot.overflow = true;
  snapshot.loads_safe_required = true;

  snapshot.wifi_connected = true;
  snapshot.wifi_state = WifiState::kConnecting;
  snapshot.wifi_attempt = 0xFFFFFFFFu;
  snapshot.wifi_rssi = -32768;
  std::snprintf(snapshot.ip, sizeof(snapshot.ip), "255.255.255.255");
  std::snprintf(snapshot.ssid, sizeof(snapshot.ssid), "AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA");
  snapshot.link_connects = 0xFFFFFFFFu;
  snapshot.link_disconnects = 0xFFFFFFFFu;
  snapshot.link_last_outage_ms = 0xFFFFFFFFu;
  snapshot.link_longest_outage_ms = 0xFFFFFFFFu;

  snapshot.log_accepted = 0xFFFFFFFFu;
  snapshot.log_dropped = 0xFFFFFFFFu;
  snapshot.log_suppressed = 0xFFFFFFFFu;

  snapshot.web_requests = 0xFFFFFFFFu;
  snapshot.web_truncated = 0xFFFFFFFFu;
  return snapshot;
}

}  // namespace

HYDRO_TEST(StatusJson, Format_fullSnapshot_containsAllSections) {
  char buffer[kStatusJsonCapacity] = {};
  size_t length = 0;
  HYDRO_CHECK(formatStatusJson(makeSnapshot(), buffer, sizeof(buffer), length));

  HYDRO_CHECK(contains(buffer, "\"firmware\":\"0.1.0\""));
  HYDRO_CHECK(contains(buffer, "\"firmware_version\":\"0.1.0\""));
  HYDRO_CHECK(contains(buffer, "\"web_version\":\"0.2.0\""));
  HYDRO_CHECK(contains(buffer, "\"heap\":{\"free\":210000"));
  HYDRO_CHECK(contains(buffer, "\"time\":{"));
  HYDRO_CHECK(contains(buffer, "\"temperature\":{"));
  HYDRO_CHECK(contains(buffer, "\"climate\":{"));
  HYDRO_CHECK(contains(buffer, "\"temperature_c10\":247"));
  HYDRO_CHECK(contains(buffer, "\"humidity_centi_percent\":5834"));
  HYDRO_CHECK(contains(buffer, "\"manual_stage\":1"));
  HYDRO_CHECK(contains(buffer, "\"i2c\":{"));
  HYDRO_CHECK(contains(buffer, "\"loads\":{"));
  HYDRO_CHECK(contains(buffer, "\"automation\":{"));
  HYDRO_CHECK(contains(buffer, "\"safety\":{"));
  HYDRO_CHECK(contains(buffer, "\"net\":{"));
  HYDRO_CHECK(contains(buffer, "\"schema_version\":2"));
  HYDRO_CHECK(contains(buffer, "\"log\":{"));
  HYDRO_CHECK(contains(buffer, "\"web\":{"));
  HYDRO_CHECK(contains(buffer, "\"led\":{"));
  HYDRO_CHECK(contains(buffer, "\"last_connect_error\":-4"));
  HYDRO_CHECK(contains(buffer, "\"last_tls_error\":-9984"));
  HYDRO_CHECK_EQ(length, std::strlen(buffer));
}

HYDRO_TEST(StatusJson, Format_waterQuality_containsCurrentValuesAndScale) {
  char buffer[kStatusJsonCapacity] = {};
  size_t length = 0;
  HYDRO_CHECK(formatStatusJson(makeSnapshot(), buffer, sizeof(buffer), length));
  HYDRO_CHECK(contains(buffer, "\"water_quality\":{\"ppm_scale\":500"));
  HYDRO_CHECK(contains(buffer, "\"milli\":7125"));
  HYDRO_CHECK(contains(buffer, "\"ppm\":1250"));
  HYDRO_CHECK(contains(buffer, "\"ec_milli_mscm\":2500"));
}

/// @brief HTTP transport receives exactly the formatted JSON body length.
HYDRO_TEST(StatusJson, Format_bodyLength_matchesCompleteBody) {
  char buffer[kStatusJsonCapacity] = {};
  size_t length = 0;
  HYDRO_CHECK(formatStatusJson(makeSnapshot(), buffer, sizeof(buffer), length));

  HYDRO_CHECK_EQ(length, std::strlen(buffer));
  HYDRO_CHECK_EQ(buffer[length], '\0');
  HYDRO_CHECK(length + 1 < sizeof(buffer));
  HYDRO_CHECK_EQ(buffer[length + 1], '\0');
}

HYDRO_TEST(StatusJson, Format_reliableTime_writesIsoLocalTime) {
  char buffer[kStatusJsonCapacity] = {};
  size_t length = 0;
  HYDRO_CHECK(formatStatusJson(makeSnapshot(), buffer, sizeof(buffer), length));
  HYDRO_CHECK(contains(buffer, "\"reliable\":true"));
  HYDRO_CHECK(contains(buffer, "\"local\":\"2026-11-20T12:34:56\""));
  HYDRO_CHECK(contains(buffer, "\"utc_offset_minutes\":180"));
}

HYDRO_TEST(StatusJson, Format_unreliableTime_reportsStatusToken) {
  StatusSnapshot snapshot = makeSnapshot();
  snapshot.time_reliable = false;
  snapshot.time_status = TimeStatus::kReadFailed;

  char buffer[kStatusJsonCapacity] = {};
  size_t length = 0;
  HYDRO_CHECK(formatStatusJson(snapshot, buffer, sizeof(buffer), length));
  HYDRO_CHECK(contains(buffer, "\"reliable\":false"));
  HYDRO_CHECK(contains(buffer, "\"status\":\"read_failed\""));
}

HYDRO_TEST(StatusJson, Format_networkFallback_reportsSource) {
  StatusSnapshot snapshot = makeSnapshot();
  snapshot.time_suspect = true;
  snapshot.time_network_fallback = true;
  snapshot.time_grace_remaining_ms = 30u * 60000u;

  char buffer[kStatusJsonCapacity] = {};
  size_t length = 0;
  HYDRO_CHECK(formatStatusJson(snapshot, buffer, sizeof(buffer), length));
  HYDRO_CHECK(contains(buffer, "\"network_fallback\":true"));
  HYDRO_CHECK(contains(buffer, "\"grace_remaining_ms\":1800000"));
}

HYDRO_TEST(StatusJson, Format_negativeTemperature_keepsSign) {
  StatusSnapshot snapshot = makeSnapshot();
  snapshot.temperature_c10 = -55;

  char buffer[kStatusJsonCapacity] = {};
  size_t length = 0;
  HYDRO_CHECK(formatStatusJson(snapshot, buffer, sizeof(buffer), length));
  HYDRO_CHECK(contains(buffer, "\"c10\":-55"));
}

HYDRO_TEST(StatusJson, Format_scratchpad_isReportedAsHex) {
  // Сырые байты — единственное доказательство, что датчик ответил: при «ok» и
  // нулевых байтах температуры видно, прошло ли преобразование.
  StatusSnapshot snapshot = makeSnapshot();

  char buffer[kStatusJsonCapacity] = {};
  size_t length = 0;
  HYDRO_CHECK(formatStatusJson(snapshot, buffer, sizeof(buffer), length));
  HYDRO_CHECK(contains(buffer, "\"scratchpad\":\"50054B467FFF0C101C\""));
}

/// @brief Окно температуры: подозрение и остаток окна — оба присутствуют.
HYDRO_TEST(StatusJson, Format_temperatureGrace_isReported) {
  StatusSnapshot snapshot = makeSnapshot();
  snapshot.temperature_suspect = true;
  snapshot.temperature_grace_remaining_ms = 90000;

  char buffer[kStatusJsonCapacity] = {};
  size_t length = 0;
  HYDRO_CHECK(formatStatusJson(snapshot, buffer, sizeof(buffer), length));
  HYDRO_CHECK(contains(buffer, "\"suspect\":true"));
  HYDRO_CHECK(contains(buffer, "\"grace_remaining_ms\":90000"));
}

HYDRO_TEST(StatusJson, Format_missingTemperature_reportsNoData) {
  StatusSnapshot snapshot = makeSnapshot();
  snapshot.temperature_status = TempStatus::kNoData;

  char buffer[kStatusJsonCapacity] = {};
  size_t length = 0;
  HYDRO_CHECK(formatStatusJson(snapshot, buffer, sizeof(buffer), length));
  HYDRO_CHECK(contains(buffer, "\"status\":\"no_data\""));
}

HYDRO_TEST(StatusJson, Format_devices_mapMaskBits) {
  StatusSnapshot snapshot = makeSnapshot();
  snapshot.i2c_mask = 0x05;  // Ответили 0x08 (свет) и 0x10 (вентиляторы, насос).

  char buffer[kStatusJsonCapacity] = {};
  size_t length = 0;
  HYDRO_CHECK(formatStatusJson(snapshot, buffer, sizeof(buffer), length));
  HYDRO_CHECK(contains(buffer, "\"light\":true"));
  HYDRO_CHECK(contains(buffer, "\"heater_pump\":false"));
  HYDRO_CHECK(contains(buffer, "\"fan_pump\":true"));
  HYDRO_CHECK(contains(buffer, "\"rtc\":false"));
}
HYDRO_TEST(StatusJson, Format_alarmLatched_reportsSafetyFlags) {
  StatusSnapshot snapshot = makeSnapshot();
  snapshot.alarm_low_level = true;
  snapshot.loads_safe_required = true;
  snapshot.pump_allowed = false;
  snapshot.heater_allowed = false;
  snapshot.watering_allowed = false;

  char buffer[kStatusJsonCapacity] = {};
  size_t length = 0;
  HYDRO_CHECK(formatStatusJson(snapshot, buffer, sizeof(buffer), length));
  HYDRO_CHECK(contains(buffer, "\"low_level_latched\":true"));
  HYDRO_CHECK(contains(buffer, "\"loads_safe_required\":true"));
  HYDRO_CHECK(contains(buffer, "\"pump_allowed\":false"));
  HYDRO_CHECK(contains(buffer, "\"watering_allowed\":false"));
}

HYDRO_TEST(StatusJson, Format_overflow_isReportedSeparately) {
  StatusSnapshot snapshot = makeSnapshot();
  snapshot.overflow = true;

  char buffer[kStatusJsonCapacity] = {};
  size_t length = 0;
  HYDRO_CHECK(formatStatusJson(snapshot, buffer, sizeof(buffer), length));
  HYDRO_CHECK(contains(buffer, "\"overflow\":true"));
  // Перелив не запрещает насос: это только информация (AGENTS.md §9.3.2).
  HYDRO_CHECK(contains(buffer, "\"pump_allowed\":true"));
}

HYDRO_TEST(StatusJson, Format_floats_reportsRawLevelAndInterpretation) {
  StatusSnapshot snapshot = makeSnapshot();
  snapshot.float_min_raw_high = false;
  snapshot.float_max_raw_high = true;
  snapshot.float_min_triggered = true;
  snapshot.float_max_triggered = false;
  snapshot.float_min_active_high = false;
  snapshot.float_max_active_high = false;

  char buffer[kStatusJsonCapacity] = {};
  size_t length = 0;
  HYDRO_CHECK(formatStatusJson(snapshot, buffer, sizeof(buffer), length));
  HYDRO_CHECK(contains(buffer, "\"floats\":{"));
  HYDRO_CHECK(contains(buffer, "\"min_raw_high\":false"));
  HYDRO_CHECK(contains(buffer, "\"max_raw_high\":true"));
  HYDRO_CHECK(contains(buffer, "\"min_triggered\":true"));
  HYDRO_CHECK(contains(buffer, "\"max_triggered\":false"));
  HYDRO_CHECK(contains(buffer, "\"min_active_high\":false"));
}

HYDRO_TEST(StatusJson, Format_activeHighPolarity_isReported) {
  StatusSnapshot snapshot = makeSnapshot();
  snapshot.float_min_active_high = true;

  char buffer[kStatusJsonCapacity] = {};
  size_t length = 0;
  HYDRO_CHECK(formatStatusJson(snapshot, buffer, sizeof(buffer), length));
  HYDRO_CHECK(contains(buffer, "\"min_active_high\":true"));
}

HYDRO_TEST(StatusJson, Format_pumpPhase_usesToken) {
  StatusSnapshot snapshot = makeSnapshot();
  snapshot.pump_phase = PumpPhase::kRunning;

  char buffer[kStatusJsonCapacity] = {};
  size_t length = 0;
  HYDRO_CHECK(formatStatusJson(snapshot, buffer, sizeof(buffer), length));
  HYDRO_CHECK(contains(buffer, "\"pump_phase\":\"running\""));
}

/// @brief Признак заморозки цикла полива виден в JSON.
HYDRO_TEST(StatusJson, Format_pumpHeld_isReported) {
  StatusSnapshot snapshot = makeSnapshot();
  snapshot.pump_phase = PumpPhase::kPaused;
  snapshot.pump_held = true;

  char buffer[kStatusJsonCapacity] = {};
  size_t length = 0;
  HYDRO_CHECK(formatStatusJson(snapshot, buffer, sizeof(buffer), length));
  HYDRO_CHECK(contains(buffer, "\"pump_held\":true"));

  snapshot.pump_held = false;
  HYDRO_CHECK(formatStatusJson(snapshot, buffer, sizeof(buffer), length));
  HYDRO_CHECK(contains(buffer, "\"pump_held\":false"));
}

HYDRO_TEST(StatusJson, Format_ssidWithQuote_isEscaped) {
  StatusSnapshot snapshot = makeSnapshot();
  std::snprintf(snapshot.ssid, sizeof(snapshot.ssid), "my\"net");

  char buffer[kStatusJsonCapacity] = {};
  size_t length = 0;
  HYDRO_CHECK(formatStatusJson(snapshot, buffer, sizeof(buffer), length));
  HYDRO_CHECK(contains(buffer, "\"ssid\":\"my\\\"net\""));
}

HYDRO_TEST(StatusJson, Format_smallBuffer_returnsFalseAndTerminates) {
  char buffer[32] = {};
  size_t length = 0;
  HYDRO_CHECK(!formatStatusJson(makeSnapshot(), buffer, sizeof(buffer), length));
  HYDRO_CHECK_EQ(buffer[sizeof(buffer) - 1], 0);
}

HYDRO_TEST(StatusJson, Format_worstCase_fitsDocumentedCapacity) {
  char buffer[kStatusJsonCapacity] = {};
  size_t length = 0;
  HYDRO_CHECK(formatStatusJson(makeWorstCaseSnapshot(), buffer, sizeof(buffer), length));
  HYDRO_CHECK(length < kStatusJsonCapacity);
}

HYDRO_TEST(StatusJson, Format_anySnapshot_hasBalancedBraces) {
  char buffer[kStatusJsonCapacity] = {};
  size_t length = 0;
  HYDRO_CHECK(formatStatusJson(makeSnapshot(), buffer, sizeof(buffer), length));

  int depth = 0;
  bool escaped = false;
  bool inside_string = false;
  for (size_t index = 0; index < length; ++index) {
    const char symbol = buffer[index];
    if (escaped) {
      escaped = false;
      continue;
    }
    if (symbol == '\\') {
      escaped = true;
    } else if (symbol == '"') {
      inside_string = !inside_string;
    } else if (!inside_string && symbol == '{') {
      ++depth;
    } else if (!inside_string && symbol == '}') {
      --depth;
      HYDRO_CHECK(depth >= 0);
    }
  }
  HYDRO_CHECK_EQ(depth, 0);
  HYDRO_CHECK(!inside_string);
  HYDRO_CHECK_EQ(buffer[0], '{');
  HYDRO_CHECK_EQ(buffer[length - 1], '}');
}
HYDRO_TEST(StatusJson, Format_includesManualWateringPermissionAndSettings) {
  StatusSnapshot snapshot = makeSnapshot();
  snapshot.service.manual_watering_allowed = false;
  snapshot.service.manual_watering_reason = hydro::service::DenyReason::kWateringWindowClosed;
  snapshot.service.channel_allowed[static_cast<uint8_t>(hydro::service::ServiceChannel::kPump)] =
      false;
  snapshot.pump_manual = true;
  char buffer[kStatusJsonCapacity] = {};
  size_t length = 0;
  HYDRO_CHECK(formatStatusJson(snapshot, buffer, sizeof(buffer), length));
  HYDRO_CHECK(contains(buffer, "\"pump_manual\":true"));
  HYDRO_CHECK(contains(buffer, "\"manual_watering_allowed\":false"));
  HYDRO_CHECK(contains(buffer, "\"manual_watering_reason\":\"watering_window_closed\""));
  HYDRO_CHECK(contains(buffer, "\"settings\":{"));
  HYDRO_CHECK(contains(buffer, "\"channels\":{"));
}

HYDRO_TEST(StatusJson, Format_page_hasRtcNetAndTimers) {
  StatusSnapshot snapshot = makeSnapshot();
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
  snapshot.heater_on_elapsed_ms = 90000;
  snapshot.heater_on_total_ms = 3725000;
  snapshot.heater_on_count = 4;
  snapshot.heater_pause_remaining_ms = 120000;
  snapshot.heater_min_pause_s = 300;
  snapshot.fan_mode = FanMode::kPeriodic;
  snapshot.fan_phase_remaining_ms = 120000;
  snapshot.fan_phase_elapsed_ms = 60000;
  snapshot.fan_phase_total_ms = 180000;
  snapshot.fan_on_seconds = 60;
  snapshot.fan_off_seconds = 180;

  char buffer[kStatusJsonCapacity] = {};
  size_t length = 0;
  HYDRO_CHECK(formatStatusJson(snapshot, buffer, sizeof(buffer), length));

  HYDRO_CHECK(contains(buffer, "\"rtc\":\"2026-11-20T12:34:52\""));
  HYDRO_CHECK(contains(buffer, "\"rtc_valid\":true"));
  HYDRO_CHECK(contains(buffer, "\"net\":\"2026-11-20T12:34:56\""));
  HYDRO_CHECK(contains(buffer, "\"delta_s\":4"));
  HYDRO_CHECK(contains(buffer, "\"current_delta_s\":1"));
  HYDRO_CHECK(contains(buffer, "\"heater_on_elapsed_ms\":90000"));
  HYDRO_CHECK(contains(buffer, "\"heater_pause_remaining_ms\":120000"));
  HYDRO_CHECK(contains(buffer, "\"fan_phase_total_ms\":180000"));
  HYDRO_CHECK(contains(buffer, "\"fan_mode\":\"periodic\""));
}

HYDRO_TEST(StatusJson, Format_withoutRtcAndNet_writesNulls) {
  StatusSnapshot snapshot = makeSnapshot();
  snapshot.has_rtc_time = false;
  snapshot.has_network_time = false;

  char buffer[kStatusJsonCapacity] = {};
  size_t length = 0;
  HYDRO_CHECK(formatStatusJson(snapshot, buffer, sizeof(buffer), length));
  HYDRO_CHECK(contains(buffer, "\"rtc\":null"));
  HYDRO_CHECK(contains(buffer, "\"net\":null"));
}

HYDRO_TEST(StatusJson, Format_fanOffMode_tokenIsOff) {
  StatusSnapshot snapshot = makeSnapshot();
  snapshot.fan_mode = FanMode::kOff;

  char buffer[kStatusJsonCapacity] = {};
  size_t length = 0;
  HYDRO_CHECK(formatStatusJson(snapshot, buffer, sizeof(buffer), length));
  HYDRO_CHECK(contains(buffer, "\"fan_mode\":\"off\""));
}
