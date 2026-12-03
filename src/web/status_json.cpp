#include "hydro/web/status_json.hpp"

#include "hydro/net/wifi_manager.hpp"
#include "hydro/pump/pump_cycle.hpp"
#include "hydro/sensors/climate.hpp"
#include "hydro/sensors/i2c_devices.hpp"
#include "hydro/sensors/temperature.hpp"
#include "hydro/sensors/water_quality.hpp"
#include "hydro/time/time_manager.hpp"
#include "hydro/web/detail/text_buffer.hpp"

namespace hydro {
namespace web {
namespace {

using detail::TextBuffer;

/// @brief Имя исхода обращения к источнику времени для JSON.
const char* timeStatusToken(time::TimeStatus status) noexcept {
  switch (status) {
    case time::TimeStatus::kOk:
      return "ok";
    case time::TimeStatus::kNoSource:
      return "no_source";
    case time::TimeStatus::kReadFailed:
      return "read_failed";
    case time::TimeStatus::kInvalidTime:
      return "invalid_time";
    case time::TimeStatus::kRtcWriteFailed:
      return "rtc_write_failed";
  }
  return "unknown";
}

/// @brief Имя исхода измерения температуры для JSON.
const char* temperatureStatusToken(sensors::TempStatus status) noexcept {
  switch (status) {
    case sensors::TempStatus::kOk:
      return "ok";
    case sensors::TempStatus::kDisconnected:
      return "disconnected";
    case sensors::TempStatus::kOutOfRange:
      return "out_of_range";
    case sensors::TempStatus::kNoData:
      return "no_data";
  }
  return "unknown";
}

/// @brief Имя того, чем держится линия, для JSON.
const char* wiringToken(sensors::LineWiring wiring) noexcept {
  switch (wiring) {
    case sensors::LineWiring::kExternalPullUp:
      return "external_pull_up";
    case sensors::LineWiring::kFloating:
      return "floating";
    case sensors::LineWiring::kExternalPullDown:
      return "external_pull_down";
  }
  return "unknown";
}

/// @brief Имя состояния шины 1-Wire для JSON.
const char* temperatureBusToken(sensors::TemperatureBus state) noexcept {
  switch (state) {
    case sensors::TemperatureBus::kOk:
      return "ok";
    case sensors::TemperatureBus::kNoPresence:
      return "no_presence";
    case sensors::TemperatureBus::kNotEnumerated:
      return "not_enumerated";
    case sensors::TemperatureBus::kLineLow:
      return "line_low";
  }
  return "unknown";
}

/// @brief Имя состояния линии 1-Wire для JSON.
const char* temperatureLineToken(sensors::LineState state) noexcept {
  switch (state) {
    case sensors::LineState::kPulledUp:
      return "pulled_up";
    case sensors::LineState::kUncertain:
      return "uncertain";
    case sensors::LineState::kHeldLow:
      return "held_low";
  }
  return "unknown";
}

/// @brief Имя состояния автомата Wi-Fi для JSON.
const char* wifiStateToken(net::WifiState state) noexcept {
  switch (state) {
    case net::WifiState::kIdle:
      return "idle";
    case net::WifiState::kConnecting:
      return "connecting";
    case net::WifiState::kConnected:
      return "connected";
    case net::WifiState::kBackoff:
      return "backoff";
  }
  return "unknown";
}

/// @brief Имя фазы цикла полива для JSON.
const char* pumpPhaseToken(pump::PumpPhase phase) noexcept {
  switch (phase) {
    case pump::PumpPhase::kIdle:
      return "idle";
    case pump::PumpPhase::kRunning:
      return "running";
    case pump::PumpPhase::kPaused:
      return "paused";
  }
  return "unknown";
}

/// @brief Имя режима вентиляторов для JSON.
const char* fanModeToken(settings::FanMode mode) noexcept {
  switch (mode) {
    case settings::FanMode::kOff:
      return "off";
    case settings::FanMode::kAlways:
      return "always";
    case settings::FanMode::kPeriodic:
      return "periodic";
  }
  return "unknown";
}

/// @brief Дописать булево значение в стиле JSON.
bool appendBool(TextBuffer& text, const char* name, bool value) noexcept {
  return text.appendf("\"%s\":%s", name, value ? "true" : "false");
}

}  // namespace

bool formatStatusJson(const StatusSnapshot& snapshot, char* out, size_t capacity,
                      size_t& length) noexcept {
  TextBuffer text(out, capacity);

  text.append("{\"schema_version\":2,\"firmware\":\"");
  text.appendJsonString(snapshot.firmware);
  text.append("\",\"firmware_version\":\"");
  text.appendJsonString(snapshot.firmware);
  text.append("\",\"web_version\":\"");
  text.appendJsonString(snapshot.web_version);
  text.append("\"");
  text.appendf(",\"uptime_ms\":%lu", static_cast<unsigned long>(snapshot.uptime_ms));
  text.appendf(",\"reset_reason\":%u", static_cast<unsigned>(snapshot.reset_reason));

  // Память.
  text.append(",\"heap\":{\"free\":");
  text.appendf("%lu", static_cast<unsigned long>(snapshot.heap_free));
  text.append(",\"min_free\":");
  text.appendf("%lu", static_cast<unsigned long>(snapshot.heap_min_free));
  text.append("}");

  // Время.
  text.append(",\"time\":{\"reliable\":");
  text.append(snapshot.time_reliable ? "true" : "false");
  text.append(",\"status\":\"");
  text.append(timeStatusToken(snapshot.time_status));
  text.append("\",\"local\":");
  text.appendf("\"%04u-%02u-%02uT%02u:%02u:%02u\"", static_cast<unsigned>(snapshot.year),
               static_cast<unsigned>(snapshot.month), static_cast<unsigned>(snapshot.day),
               static_cast<unsigned>(snapshot.hour), static_cast<unsigned>(snapshot.minute),
               static_cast<unsigned>(snapshot.second));
  text.appendf(",\"utc_offset_minutes\":%d", static_cast<int>(snapshot.utc_offset_minutes));
  text.append(",\"suspect\":");
  text.append(snapshot.time_suspect ? "true" : "false");
  text.append(",\"network_fallback\":");
  text.append(snapshot.time_network_fallback ? "true" : "false");
  text.appendf(",\"grace_remaining_ms\":%lu",
               static_cast<unsigned long>(snapshot.time_grace_remaining_ms));
  // Отдельно время источника (RTC) и последняя сетевая сверка: по ним видно,
  // насколько часы ушли от эталона.
  if (snapshot.has_rtc_time) {
    text.appendf(
        ",\"rtc\":\"%04u-%02u-%02uT%02u:%02u:%02u\"", static_cast<unsigned>(snapshot.rtc_year),
        static_cast<unsigned>(snapshot.rtc_month), static_cast<unsigned>(snapshot.rtc_day),
        static_cast<unsigned>(snapshot.rtc_hour), static_cast<unsigned>(snapshot.rtc_minute),
        static_cast<unsigned>(snapshot.rtc_second));
    text.append(",\"rtc_valid\":");
    text.append(snapshot.rtc_time_valid ? "true" : "false");
  } else {
    text.append(",\"rtc\":null");
  }
  if (snapshot.has_network_time) {
    text.appendf(
        ",\"net\":\"%04u-%02u-%02uT%02u:%02u:%02u\"", static_cast<unsigned>(snapshot.net_year),
        static_cast<unsigned>(snapshot.net_month), static_cast<unsigned>(snapshot.net_day),
        static_cast<unsigned>(snapshot.net_hour), static_cast<unsigned>(snapshot.net_minute),
        static_cast<unsigned>(snapshot.net_second));
  } else {
    text.append(",\"net\":null");
  }
  text.appendf(",\"delta_s\":%ld", static_cast<long>(snapshot.time_delta_seconds));
  text.appendf(",\"current_delta_s\":%ld", static_cast<long>(snapshot.time_current_delta_seconds));
  text.appendf(",\"syncs\":%lu", static_cast<unsigned long>(snapshot.time_syncs));
  text.appendf(",\"rtc_fail\":%lu", static_cast<unsigned long>(snapshot.rtc_write_failures));
  text.append("}");

  // Датчики.
  text.append(",\"temperature\":{\"status\":\"");
  text.append(temperatureStatusToken(snapshot.temperature_status));
  text.appendf("\",\"c10\":%d", static_cast<int>(snapshot.temperature_c10));
  text.appendf(",\"updates\":%lu", static_cast<unsigned long>(snapshot.temperature_updates));
  // Окно температуры: показывает, что значение ещё удерживается после сбоя и
  // через сколько оно потеряет достоверность. Пока окно идёт, статус остаётся
  // «ok» — на нестабильной шине один сбой не выключает нагреватель.
  text.append(",\"suspect\":");
  text.append(snapshot.temperature_suspect ? "true" : "false");
  text.appendf(",\"grace_remaining_ms\":%lu",
               static_cast<unsigned long>(snapshot.temperature_grace_remaining_ms));
  text.append(",\"bus\":\"");
  text.append(temperatureBusToken(snapshot.temperature_bus));
  text.appendf("\",\"devices\":%u", static_cast<unsigned>(snapshot.temperature_devices));
  text.append(",\"line_state\":\"");
  text.append(temperatureLineToken(snapshot.temperature_line_state));
  text.appendf("\",\"pin\":%u", static_cast<unsigned>(snapshot.temperature_pin));
  text.appendf(",\"reset_tries\":%lu",
               static_cast<unsigned long>(snapshot.temperature_reset_tries));
  text.appendf(",\"reset_hits\":%lu", static_cast<unsigned long>(snapshot.temperature_reset_hits));
  text.appendf(",\"search_fails\":%lu",
               static_cast<unsigned long>(snapshot.temperature_search_fails));
  text.appendf(",\"recovery_attempts\":%u",
               static_cast<unsigned>(snapshot.temperature_recovery_attempts));
  text.appendf(",\"recovery_successes\":%u",
               static_cast<unsigned>(snapshot.temperature_recovery_successes));
  text.appendf(",\"direct_reads\":%lu",
               static_cast<unsigned long>(snapshot.temperature_direct_reads));
  text.appendf(",\"direct_hits\":%lu",
               static_cast<unsigned long>(snapshot.temperature_direct_hits));
  // Сырые байты скрэтпада: показывают, ответил ли датчик вообще и прошло ли
  // преобразование. Без них «ok» при нулевой температуре неотличим от пустой линии.
  text.append(",\"scratchpad\":\"");
  for (uint8_t index = 0; index < 9; ++index) {
    text.appendf("%02X", static_cast<unsigned>(snapshot.temperature_scratchpad[index]));
  }
  text.append("\"");
  text.append(",\"line_wiring\":\"");
  text.append(wiringToken(snapshot.temperature_line_wiring));
  text.append("\"");
  text.append(",\"parasite\":");
  text.append(snapshot.temperature_parasite ? "true" : "false");
  text.append("}");

  // Воздух и влажность: AHT10 необязателен и не входит в critical_failure.
  text.append(",\"climate\":{\"status\":\"");
  text.append(sensors::toString(snapshot.climate_status));
  text.append("\",\"present\":");
  text.append(snapshot.climate_present ? "true" : "false");
  text.appendf(
      ",\"address\":%u,\"sda\":%u,\"scl\":%u", static_cast<unsigned>(sensors::kAht10Address),
      static_cast<unsigned>(sensors::kAht10SdaPin), static_cast<unsigned>(sensors::kAht10SclPin));
  text.appendf(",\"temperature_c10\":%d", static_cast<int>(snapshot.climate_temperature_c10));
  text.appendf(",\"humidity_centi_percent\":%u",
               static_cast<unsigned>(snapshot.climate_humidity_centi_percent));
  text.append(",");
  appendBool(text, "suspect", snapshot.climate_suspect);
  text.appendf(",\"grace_remaining_ms\":%lu",
               static_cast<unsigned long>(snapshot.climate_grace_remaining_ms));
  text.appendf(",\"reads\":%lu,\"updates\":%lu,\"failures\":%lu}",
               static_cast<unsigned long>(snapshot.climate_reads),
               static_cast<unsigned long>(snapshot.climate_updates),
               static_cast<unsigned long>(snapshot.climate_failures));

  // pH и TDS/EC: показания и низкоуровневые параметры модулей публикуются
  // вместе, чтобы диагностика не обращалась к I²C из HTTP-задачи.
  const sensors::WaterQualitySnapshot& quality = snapshot.water_quality;
  text.append(",\"water_quality\":{\"ppm_scale\":500,\"reads\":");
  text.appendf("%lu,\"updates\":%lu,\"failures\":%lu,\"last_update_ms\":%lu",
               static_cast<unsigned long>(quality.reads),
               static_cast<unsigned long>(quality.updates),
               static_cast<unsigned long>(quality.failures),
               static_cast<unsigned long>(quality.last_update_ms));
  text.append(",\"ph\":{\"status\":\"");
  text.append(sensors::toString(quality.ph_status));
  text.append("\",\"present\":");
  text.append(quality.ph_present ? "true" : "false");
  text.appendf(
      ",\"milli\":%d,\"stable\":%s,\"version\":%u,\"known_milli_1\":%u,"
      "\"known_milli_2\":%u,\"ky_milli\":%u,\"vstp_centi_mv\":%u,"
      "\"phn_milli\":%u,\"vin_mv\":%u,\"vout_mv\":%u,\"vn_mv\":%u",
      static_cast<int>(quality.ph_milli), quality.ph_stable ? "true" : "false",
      static_cast<unsigned>(quality.ph_version), static_cast<unsigned>(quality.ph_known_milli[0]),
      static_cast<unsigned>(quality.ph_known_milli[1]), static_cast<unsigned>(quality.ph_ky_milli),
      static_cast<unsigned>(quality.ph_vstp_centi_mv), static_cast<unsigned>(quality.ph_phn_milli),
      static_cast<unsigned>(quality.ph_vin_millivolt),
      static_cast<unsigned>(quality.ph_vout_millivolt),
      static_cast<unsigned>(quality.ph_vn_millivolt));
  text.append(",\"calibration\":{");
  appendBool(text, "active", quality.ph_calibration.active);
  text.appendf(",\"stage\":%u,\"info\":%u,\"result_known\":%s,\"result_ok\":%s}",
               static_cast<unsigned>(quality.ph_calibration.stage),
               static_cast<unsigned>(quality.ph_calibration.info),
               quality.ph_calibration.result_known ? "true" : "false",
               quality.ph_calibration.result_ok ? "true" : "false");
  text.append("},\"tds\":{\"status\":\"");
  text.append(sensors::toString(quality.tds_status));
  text.append("\",\"present\":");
  text.append(quality.tds_present ? "true" : "false");
  text.appendf(
      ",\"ppm\":%u,\"module_ppm\":%u,\"ec_milli_mscm\":%lu,"
      "\"s_milli_mscm\":%lu,\"ro_ohm\":%lu,\"vout_mv\":%u,"
      "\"temperature_c10\":%d,\"version\":%u,\"known_ppm_1\":%u,"
      "\"known_ppm_2\":%u,\"frequency_hz\":%u,\"kp_centi\":%u",
      static_cast<unsigned>(quality.tds_ppm), static_cast<unsigned>(quality.tds_module_ppm),
      static_cast<unsigned long>(quality.tds_ec_milli_mscm),
      static_cast<unsigned long>(quality.tds_s_milli_mscm),
      static_cast<unsigned long>(quality.tds_ro_ohm),
      static_cast<unsigned>(quality.tds_vout_millivolt),
      static_cast<int>(quality.tds_temperature_c10), static_cast<unsigned>(quality.tds_version),
      static_cast<unsigned>(quality.tds_known_ppm[0]),
      static_cast<unsigned>(quality.tds_known_ppm[1]),
      static_cast<unsigned>(quality.tds_frequency_hz), static_cast<unsigned>(quality.tds_kp_centi));
  text.append(",\"calibration\":{");
  appendBool(text, "active", quality.tds_calibration.active);
  text.appendf(",\"stage\":%u,\"info\":%u,\"result_known\":%s,\"result_ok\":%s}",
               static_cast<unsigned>(quality.tds_calibration.stage),
               static_cast<unsigned>(quality.tds_calibration.info),
               quality.tds_calibration.result_known ? "true" : "false",
               quality.tds_calibration.result_ok ? "true" : "false");
  text.append("}}");

  text.append(",\"i2c\":{\"mask\":");
  text.appendf("%u", static_cast<unsigned>(snapshot.i2c_mask));
  text.append(",\"critical\":");
  text.append(snapshot.i2c_critical ? "true" : "false");
  text.appendf(",\"polls\":%lu", static_cast<unsigned long>(snapshot.i2c_polls));
  text.append(",\"devices\":{");
  for (uint8_t index = 0; index < sensors::kI2cDeviceCount; ++index) {
    if (index > 0) {
      text.append(",");
    }
    const bool present = (snapshot.i2c_mask & (1u << index)) != 0;
    appendBool(text, sensors::deviceName(sensors::kI2cDevices[index].role), present);
  }
  text.append("}}");

  // Нагрузки.
  text.append(",\"loads\":{");
  appendBool(text, "light", snapshot.load_light);
  text.append(",");
  appendBool(text, "heater", snapshot.load_heater);
  text.append(",");
  appendBool(text, "fans", snapshot.load_fans);
  text.appendf(",\"pump_pwm\":%u", static_cast<unsigned>(snapshot.load_pump_pwm));
  text.append(",");
  appendBool(text, "compressor", snapshot.load_compressor);
  text.append("}");

  // Автоматика.
  text.append(",\"automation\":{\"stage\":");
  text.appendf("%u", static_cast<unsigned>(snapshot.stage));
  text.appendf(",\"day\":%u", static_cast<unsigned>(snapshot.stage_day));
  text.append(",");
  appendBool(text, "calendar_used", snapshot.calendar_used);
  text.append(",");
  appendBool(text, "window_open", snapshot.water_window_open);
  text.append(",");
  appendBool(text, "night", snapshot.night);
  text.append(",\"pump_phase\":\"");
  text.append(pumpPhaseToken(snapshot.pump_phase));
  text.append("\",");
  appendBool(text, "pump_held", snapshot.pump_held);
  text.append(",");
  appendBool(text, "pump_manual", snapshot.pump_manual);
  text.appendf(",\"pump_starts_total\":%lu",
               static_cast<unsigned long>(snapshot.pump_starts_total));
  text.appendf(",\"pump_starts_window\":%lu",
               static_cast<unsigned long>(snapshot.pump_starts_window));
  text.appendf(",\"pump_starts_today\":%lu",
               static_cast<unsigned long>(snapshot.pump_starts_today));
  text.appendf(",\"pump_remaining_ms\":%lu",
               static_cast<unsigned long>(snapshot.pump_remaining_ms));
  text.appendf(",\"pump_elapsed_ms\":%lu", static_cast<unsigned long>(snapshot.pump_elapsed_ms));
  text.appendf(",\"pump_phase_total_ms\":%lu",
               static_cast<unsigned long>(snapshot.pump_phase_total_ms));
  text.appendf(",\"pump_run_seconds\":%u", static_cast<unsigned>(snapshot.pump_run_seconds));
  text.appendf(",\"pump_pause_minutes\":%u", static_cast<unsigned>(snapshot.pump_pause_minutes));
  text.appendf(",\"pump_last_pause_ms\":%lu",
               static_cast<unsigned long>(snapshot.pump_last_pause_ms));
  text.appendf(",\"pump_last_run_ms\":%lu", static_cast<unsigned long>(snapshot.pump_last_run_ms));
  text.appendf(",\"heater_on_elapsed_ms\":%lu",
               static_cast<unsigned long>(snapshot.heater_on_elapsed_ms));
  text.appendf(",\"heater_on_total_ms\":%lu",
               static_cast<unsigned long>(snapshot.heater_on_total_ms));
  text.appendf(",\"heater_on_count\":%lu", static_cast<unsigned long>(snapshot.heater_on_count));
  text.appendf(",\"heater_pause_remaining_ms\":%lu",
               static_cast<unsigned long>(snapshot.heater_pause_remaining_ms));
  text.appendf(",\"heater_min_pause_s\":%u", static_cast<unsigned>(snapshot.heater_min_pause_s));
  text.appendf(",\"fan_phase_remaining_ms\":%lu",
               static_cast<unsigned long>(snapshot.fan_phase_remaining_ms));
  text.appendf(",\"fan_phase_elapsed_ms\":%lu",
               static_cast<unsigned long>(snapshot.fan_phase_elapsed_ms));
  text.appendf(",\"fan_phase_total_ms\":%lu",
               static_cast<unsigned long>(snapshot.fan_phase_total_ms));
  text.appendf(",\"fan_on_seconds\":%u", static_cast<unsigned>(snapshot.fan_on_seconds));
  text.appendf(",\"fan_off_seconds\":%u", static_cast<unsigned>(snapshot.fan_off_seconds));
  text.append(",\"fan_mode\":\"");
  text.append(fanModeToken(snapshot.fan_mode));
  text.append("\"");
  text.appendf(",\"hold_remaining_ms\":%lu",
               static_cast<unsigned long>(snapshot.hold_remaining_ms));
  text.append("}");

  // Защита.
  text.append(",\"safety\":{");
  appendBool(text, "low_level_latched", snapshot.alarm_low_level);
  text.append(",");
  appendBool(text, "overflow", snapshot.overflow);
  text.append(",");
  appendBool(text, "pump_allowed", snapshot.pump_allowed);
  text.append(",");
  appendBool(text, "heater_allowed", snapshot.heater_allowed);
  text.append(",");
  appendBool(text, "watering_allowed", snapshot.watering_allowed);
  text.append(",");
  appendBool(text, "loads_safe_required", snapshot.loads_safe_required);
  text.append("}");

  // Сервисный режим и разовый полив.
  text.append(",\"service\":{");
  appendBool(text, "active", snapshot.service.active);
  text.appendf(",\"remaining_ms\":%lu", static_cast<unsigned long>(snapshot.service.remaining_ms));
  text.appendf(",\"pending_commands\":%u",
               static_cast<unsigned>(snapshot.service.pending_commands));
  text.appendf(",\"commands_total\":%lu",
               static_cast<unsigned long>(snapshot.service.commands_total));
  text.appendf(",\"refused_total\":%lu",
               static_cast<unsigned long>(snapshot.service.refused_total));
  text.append(",");
  appendBool(text, "manual_watering_allowed", snapshot.service.manual_watering_allowed);
  text.append(",\"manual_watering_reason\":\"");
  text.append(service::denyReasonToken(snapshot.service.manual_watering_reason));
  text.append("\"");
  text.append(",\"channels\":{");
  for (uint8_t index = 0; index < service::kServiceChannelCount; ++index) {
    if (index > 0) {
      text.append(",");
    }
    const service::ServiceChannel channel = static_cast<service::ServiceChannel>(index);
    text.append("\"");
    text.append(service::channelName(channel));
    text.append("\":{");
    appendBool(text, "on", snapshot.service.channel_on[index]);
    text.append(",");
    appendBool(text, "allowed", snapshot.service.channel_allowed[index]);
    text.append(",\"reason\":\"");
    text.append(service::denyReasonToken(snapshot.service.channel_reason[index]));
    text.append("\"}");
  }
  text.append("}}");

  text.append(",\"settings\":{");
  text.appendf("\"light_on_h\":%u,\"light_on_m\":%u,\"light_off_h\":%u,\"light_off_m\":%u",
               static_cast<unsigned>(snapshot.settings.light_on.hour),
               static_cast<unsigned>(snapshot.settings.light_on.minute),
               static_cast<unsigned>(snapshot.settings.light_off.hour),
               static_cast<unsigned>(snapshot.settings.light_off.minute));
  text.appendf(",\"heater_setpoint_c10\":%d,\"heater_hysteresis_c10\":%u,\"heater_min_pause_s\":%u",
               static_cast<int>(snapshot.settings.heater_setpoint_c10),
               static_cast<unsigned>(snapshot.settings.heater_hysteresis_c10),
               static_cast<unsigned>(snapshot.settings.heater_min_pause_s));
  text.appendf(",\"pump_pwm_level\":%u,\"pump_pwm_freq_hz\":%u",
               static_cast<unsigned>(snapshot.settings.pump_pwm_level),
               static_cast<unsigned>(snapshot.settings.pump_pwm_freq_hz));
  text.appendf(
      ",\"watering_start_h\":%u,\"watering_start_m\":%u,\"watering_end_h\":%u,\"watering_end_m\":%"
      "u",
      static_cast<unsigned>(snapshot.settings.watering_window_start.hour),
      static_cast<unsigned>(snapshot.settings.watering_window_start.minute),
      static_cast<unsigned>(snapshot.settings.watering_window_end.hour),
      static_cast<unsigned>(snapshot.settings.watering_window_end.minute));
  for (uint8_t index = 0; index < settings::kStageCount; ++index) {
    const unsigned number = static_cast<unsigned>(index) + 1U;
    text.appendf(",\"stage%u_run_s\":%u,\"stage%u_pause_min\":%u", number,
                 static_cast<unsigned>(snapshot.settings.stages[index].run_seconds), number,
                 static_cast<unsigned>(snapshot.settings.stages[index].pause_minutes));
  }
  text.append(",\"stage_mode\":\"");
  text.append(snapshot.settings.stage_mode == settings::StageMode::kCalendar ? "calendar"
                                                                             : "manual");
  text.appendf("\",\"manual_stage\":%u,\"stage1_days\":%u,\"stage2_days\":%u",
               static_cast<unsigned>(snapshot.settings.manual_stage) + 1U,
               static_cast<unsigned>(snapshot.settings.stage1_days),
               static_cast<unsigned>(snapshot.settings.stage2_days));
  text.appendf(",\"grow_start_year\":%u,\"grow_start_month\":%u,\"grow_start_day\":%u",
               static_cast<unsigned>(snapshot.settings.grow_start_year),
               static_cast<unsigned>(snapshot.settings.grow_start_month),
               static_cast<unsigned>(snapshot.settings.grow_start_day));
  text.append(",\"fan_mode\":\"");
  text.append(fanModeToken(snapshot.settings.fan_mode));
  text.appendf(
      "\",\"fan_day_on_s\":%u,\"fan_day_off_s\":%u,\"fan_night_on_s\":%u,\"fan_night_off_s\":%u",
      static_cast<unsigned>(snapshot.settings.fan_day_on_s),
      static_cast<unsigned>(snapshot.settings.fan_day_off_s),
      static_cast<unsigned>(snapshot.settings.fan_night_on_s),
      static_cast<unsigned>(snapshot.settings.fan_night_off_s));
  text.appendf(",\"night_start_h\":%u,\"night_start_m\":%u,\"night_end_h\":%u,\"night_end_m\":%u",
               static_cast<unsigned>(snapshot.settings.night_start.hour),
               static_cast<unsigned>(snapshot.settings.night_start.minute),
               static_cast<unsigned>(snapshot.settings.night_end.hour),
               static_cast<unsigned>(snapshot.settings.night_end.minute));
  text.append(",\"float_min_polarity\":\"");
  text.append(snapshot.settings.float_min_polarity == settings::FloatPolarity::kActiveHigh ? "high"
                                                                                           : "low");
  text.append("\",\"float_max_polarity\":\"");
  text.append(snapshot.settings.float_max_polarity == settings::FloatPolarity::kActiveHigh ? "high"
                                                                                           : "low");
  text.appendf(
      "\",\"utc_offset_minutes\":%d,\"air_temperature_min_c10\":%d,\"air_temperature_max_c10\":%d,"
      "\"humidity_min_centi_percent\":%u,\"humidity_max_centi_percent\":%u}",
      static_cast<int>(snapshot.settings.utc_offset_minutes),
      static_cast<int>(snapshot.settings.air_temperature_min_c10),
      static_cast<int>(snapshot.settings.air_temperature_max_c10),
      static_cast<unsigned>(snapshot.settings.humidity_min_centi_percent),
      static_cast<unsigned>(snapshot.settings.humidity_max_centi_percent));

  text.append(",\"floats\":{");
  appendBool(text, "min_raw_high", snapshot.float_min_raw_high);
  text.append(",");
  appendBool(text, "max_raw_high", snapshot.float_max_raw_high);
  text.append(",");
  appendBool(text, "min_triggered", snapshot.float_min_triggered);
  text.append(",");
  appendBool(text, "max_triggered", snapshot.float_max_triggered);
  text.append(",");
  appendBool(text, "min_active_high", snapshot.float_min_active_high);
  text.append(",");
  appendBool(text, "max_active_high", snapshot.float_max_active_high);
  text.append(",\"min_wiring\":\"");
  text.append(wiringToken(snapshot.float_min_wiring));
  text.append("\",\"max_wiring\":\"");
  text.append(wiringToken(snapshot.float_max_wiring));
  text.append("\"");
  text.append("}");

  // Сеть.
  text.append(",\"net\":{");
  appendBool(text, "connected", snapshot.wifi_connected);
  text.append(",\"state\":\"");
  text.append(wifiStateToken(snapshot.wifi_state));
  text.append("\",\"ip\":\"");
  text.appendJsonString(snapshot.ip);
  text.append("\",\"ssid\":\"");
  text.appendJsonString(snapshot.ssid);
  text.appendf("\",\"rssi\":%d", static_cast<int>(snapshot.wifi_rssi));
  text.appendf(",\"attempt\":%lu", static_cast<unsigned long>(snapshot.wifi_attempt));
  text.appendf(",\"connects\":%lu", static_cast<unsigned long>(snapshot.link_connects));
  text.appendf(",\"disconnects\":%lu", static_cast<unsigned long>(snapshot.link_disconnects));
  text.appendf(",\"last_outage_ms\":%lu", static_cast<unsigned long>(snapshot.link_last_outage_ms));
  text.appendf(",\"longest_outage_ms\":%lu",
               static_cast<unsigned long>(snapshot.link_longest_outage_ms));
  text.append(",\"provisioning\":");
  text.append(snapshot.wifi_provisioning ? "true" : "false");
  text.append(",\"ap_password_default\":");
  text.append(snapshot.wifi_ap_password_is_default ? "true" : "false");
  text.appendf(",\"profile_count\":%u,\"ap_ssid\":\"",
               static_cast<unsigned>(snapshot.wifi_profile_count));
  text.appendJsonString(snapshot.wifi_ap_ssid);
  text.append("\",\"profile_ssids\":[");
  for (uint8_t index = 0; index < net::kWifiMaxProfiles; ++index) {
    if (index > 0) {
      text.append(",");
    }
    text.append("\"");
    text.appendJsonString(snapshot.wifi_profile_ssids[index]);
    text.append("\"");
  }
  text.append("]");
  text.append("}");

  // MQTT: credentials are deliberately excluded from the public status.
  text.append(",\"mqtt\":{");
  text.append("\"state\":\"");
  text.append(mqtt::toString(snapshot.mqtt.state));
  text.append("\",\"enabled\":");
  text.append(snapshot.mqtt.enabled ? "true" : "false");
  text.append(",\"has_password\":");
  text.append(snapshot.mqtt.has_password ? "true" : "false");
  text.appendf(",\"port\":%u", static_cast<unsigned>(snapshot.mqtt.port));
  text.appendf(",\"reconnects\":%lu", static_cast<unsigned long>(snapshot.mqtt.reconnects));
  text.appendf(",\"publish_failures\":%lu",
               static_cast<unsigned long>(snapshot.mqtt.publish_failures));
  text.appendf(",\"last_publish_ms\":%lu",
               static_cast<unsigned long>(snapshot.mqtt.last_publish_ms));
  text.appendf(",\"last_connect_error\":%ld", static_cast<long>(snapshot.mqtt.last_connect_error));
  text.appendf(",\"last_tls_error\":%ld", static_cast<long>(snapshot.mqtt.last_tls_error));
  text.append(",\"host\":\"");
  text.appendJsonString(snapshot.mqtt.host);
  text.append("\",\"username\":\"");
  text.appendJsonString(snapshot.mqtt.username);
  text.append("\",\"device_id\":\"");
  text.appendJsonString(snapshot.mqtt.device_id);
  text.append("\",\"root_topic\":\"");
  text.appendJsonString(snapshot.mqtt.root_topic);
  text.append("\"}");

  // Журнал.
  text.append(",\"log\":{");
  text.appendf("\"accepted\":%lu", static_cast<unsigned long>(snapshot.log_accepted));
  text.appendf(",\"dropped\":%lu", static_cast<unsigned long>(snapshot.log_dropped));
  text.appendf(",\"suppressed\":%lu", static_cast<unsigned long>(snapshot.log_suppressed));
  text.append("}");

  // Файловый журнал: видно, пишется ли он и не теряются ли записи.
  text.append(",\"journal\":{");
  text.appendf("\"bytes\":%lu", static_cast<unsigned long>(snapshot.log_file_bytes));
  text.appendf(",\"dropped\":%lu", static_cast<unsigned long>(snapshot.log_file_dropped));
  text.appendf(",\"rotations\":%lu", static_cast<unsigned long>(snapshot.log_file_rotations));
  text.appendf(",\"fs_free\":%lu", static_cast<unsigned long>(snapshot.fs_free_bytes));
  text.append("}");

  // Веб: счётчики нужны, чтобы нехватка буфера ответа была видна снаружи.
  text.append(",\"web\":{");
  text.appendf("\"requests\":%lu", static_cast<unsigned long>(snapshot.web_requests));
  text.appendf(",\"truncated\":%lu", static_cast<unsigned long>(snapshot.web_truncated));
  text.append(",\"last_client\":\"");
  text.appendJsonString(snapshot.web_last_client);
  text.append("\"}");

  // Индикация: по этим полям видно, что узор мигания действительно считается.
  text.append(",\"led\":{");
  appendBool(text, "on", snapshot.led_on);
  text.append("}}");

  length = text.length();
  return text.ok();
}

}  // namespace web
}  // namespace hydro