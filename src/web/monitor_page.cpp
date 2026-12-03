#include "hydro/web/monitor_page.hpp"

#include <cstdio>

#include "hydro/pump/pump_cycle.hpp"
#include "hydro/relays/loads.hpp"
#include "hydro/sensors/i2c_devices.hpp"
#include "hydro/sensors/temperature.hpp"
#include "hydro/web/detail/alarm_banner.hpp"
#include "hydro/web/detail/page_assets.hpp"
#include "hydro/web/detail/text_buffer.hpp"

namespace hydro {
namespace web {
namespace {

using detail::TextBuffer;

void appendRow(TextBuffer& text, const char* label, const char* id, const char* value,
               const char* css_class = nullptr) noexcept {
  text.append("<dt>");
  text.append(label);
  text.append("</dt><dd id=\"");
  text.append(id);
  if (css_class != nullptr) {
    text.append("\" class=\"");
    text.append(css_class);
  }
  text.append("\">");
  text.append(value);
  text.append("</dd>\n");
}

const char* onOffText(bool on) noexcept {
  return on ? "включено" : "выключено";
}

const char* yesNoText(bool value) noexcept {
  return value ? "да" : "нет";
}

const char* i2cDeviceText(bool present) noexcept {
  return present ? "доступен" : "не найден";
}

const char* temperatureStatusText(sensors::TempStatus status) noexcept {
  switch (status) {
    case sensors::TempStatus::kOk:
      return "в норме";
    case sensors::TempStatus::kDisconnected:
      return "датчик не отвечает";
    case sensors::TempStatus::kOutOfRange:
      return "значение вне диапазона";
    case sensors::TempStatus::kNoData:
      return "нет данных";
  }
  return "неизвестно";
}

const char* waterQualityStatusText(sensors::WaterQualityStatus status) noexcept {
  switch (status) {
    case sensors::WaterQualityStatus::kOk:
      return "в норме";
    case sensors::WaterQualityStatus::kDisconnected:
      return "модуль не найден";
    case sensors::WaterQualityStatus::kOutOfRange:
      return "значение вне диапазона";
    case sensors::WaterQualityStatus::kNoData:
      return "нет данных";
  }
  return "неизвестно";
}

const char* climateTemperatureState(const StatusSnapshot& snapshot) noexcept {
  if (snapshot.climate_status != sensors::ClimateStatus::kOk) {
    return "нет данных";
  }
  if (snapshot.climate_temperature_c10 < snapshot.settings.air_temperature_min_c10) {
    return "холодно";
  }
  if (snapshot.climate_temperature_c10 > snapshot.settings.air_temperature_max_c10) {
    return "жарко";
  }
  return "нормально";
}

const char* climateHumidityState(const StatusSnapshot& snapshot) noexcept {
  if (snapshot.climate_status != sensors::ClimateStatus::kOk) {
    return "нет данных";
  }
  if (snapshot.climate_humidity_centi_percent < snapshot.settings.humidity_min_centi_percent) {
    return "сухо";
  }
  if (snapshot.climate_humidity_centi_percent > snapshot.settings.humidity_max_centi_percent) {
    return "влажно";
  }
  return "нормально";
}

const char* pumpPhaseText(pump::PumpPhase phase) noexcept {
  switch (phase) {
    case pump::PumpPhase::kRunning:
      return "работает";
    case pump::PumpPhase::kPaused:
      return "пауза";
    case pump::PumpPhase::kIdle:
      return "не идёт";
  }
  return "неизвестно";
}

void formatTemperature(int16_t temperature_c10, char* out, size_t capacity) noexcept {
  const bool negative = temperature_c10 < 0;
  const int32_t magnitude = negative ? -static_cast<int32_t>(temperature_c10) : temperature_c10;
  std::snprintf(out, capacity, "%s%ld.%ld °C", negative ? "-" : "",
                static_cast<long>(magnitude / 10), static_cast<long>(magnitude % 10));
}

void formatDuration(uint32_t duration_ms, char* out, size_t capacity) noexcept {
  const uint32_t total_seconds = duration_ms / 1000U;
  const uint32_t hours = total_seconds / 3600U;
  const uint32_t minutes = (total_seconds / 60U) % 60U;
  const uint32_t seconds = total_seconds % 60U;
  if (hours > 0) {
    std::snprintf(out, capacity, "%lu ч %lu мин", static_cast<unsigned long>(hours),
                  static_cast<unsigned long>(minutes));
  } else if (minutes > 0) {
    std::snprintf(out, capacity, "%lu мин %lu с", static_cast<unsigned long>(minutes),
                  static_cast<unsigned long>(seconds));
  } else {
    std::snprintf(out, capacity, "%lu с", static_cast<unsigned long>(seconds));
  }
}

bool isDevicePresent(const StatusSnapshot& snapshot, uint8_t index) noexcept {
  return (snapshot.i2c_mask & (1u << index)) != 0;
}

void appendLoadRow(TextBuffer& text, const char* label, const char* id, bool known,
                   bool on) noexcept {
  appendRow(text, label, id, known ? onOffText(on) : "неизвестно", known ? nullptr : "bad");
}

}  // namespace

bool formatMonitorPage(const StatusSnapshot& snapshot, char* out, size_t capacity,
                       size_t& length) noexcept {
  TextBuffer text(out, capacity);
  char value[64];

  text.append(
      "<!DOCTYPE html>\n<html lang=\"ru\">\n<head>\n<meta charset=\"utf-8\">\n"
      "<meta name=\"viewport\" content=\"width=device-width, initial-scale=1\">\n"
      "<meta http-equiv=\"cache-control\" content=\"no-store\">\n"
      "<title>Гидропоника — монитор</title>\n<style>");
  text.append(detail::kPageCss);
  text.append(
      "</style>\n</head>\n<body>\n<header>\n<h1>Гидропоника</h1>\n<div class=\"meta\">прошивка ");
  text.append(snapshot.firmware);
  text.append(" · веб ");
  text.append(snapshot.web_version);
  text.append(" · <span id=\"v-ip\">");
  text.append(snapshot.ip);
  text.append("</span> · <span id=\"v-uptime\">");
  formatDuration(snapshot.uptime_ms, value, sizeof(value));
  text.append(value);
  text.append("</span></div>\n");
  text.append(detail::kPageNav);
  text.append("\n</header>\n");

  detail::appendAlarmBanner(text, snapshot);

  text.append("<main>\n<section>\n<h2>Время</h2>\n<dl>\n");
  std::snprintf(value, sizeof(value), "%04u-%02u-%02u %02u:%02u:%02u",
                static_cast<unsigned>(snapshot.year), static_cast<unsigned>(snapshot.month),
                static_cast<unsigned>(snapshot.day), static_cast<unsigned>(snapshot.hour),
                static_cast<unsigned>(snapshot.minute), static_cast<unsigned>(snapshot.second));
  appendRow(text, "Текущее время", "v-time", snapshot.time_reliable ? value : "—");
  if (!snapshot.time_reliable) {
    appendRow(text, "Состояние времени", "v-time-status", "недостоверно", "bad");
  } else if (snapshot.time_network_fallback) {
    appendRow(text, "Состояние времени", "v-time-status", "работает по NTP-резерву", "bad");
  } else if (snapshot.time_suspect) {
    appendRow(text, "Состояние времени", "v-time-status", "часы молчат, карантин", "bad");
  } else {
    appendRow(text, "Состояние времени", "v-time-status", "достоверно", "ok");
  }
  text.append("</dl>\n</section>\n");

  text.append("<section>\n<h2>Стадия и полив</h2>\n<dl>\n");
  if (snapshot.stage_day > 0) {
    std::snprintf(value, sizeof(value), "%u · день %u", static_cast<unsigned>(snapshot.stage),
                  static_cast<unsigned>(snapshot.stage_day));
  } else {
    std::snprintf(value, sizeof(value), "%u · день —", static_cast<unsigned>(snapshot.stage));
  }
  appendRow(text, "Стадия", "v-stage", value);
  appendRow(text, "Режим стадии", "v-stage-mode",
            snapshot.calendar_used ? "календарный" : "ручной");
  appendRow(text, "Окно полива", "v-window", snapshot.water_window_open ? "открыто" : "закрыто");
  appendRow(text, "Фаза полива", "v-pump-phase", pumpPhaseText(snapshot.pump_phase));
  appendRow(text, "Удержание", "v-pump-held", snapshot.pump_held ? "полив заморожен" : "нет",
            snapshot.pump_held ? "bad" : nullptr);
  formatDuration(snapshot.pump_elapsed_ms, value, sizeof(value));
  appendRow(text, "Прошло в фазе", "v-pump-elapsed", value);
  formatDuration(snapshot.pump_remaining_ms, value, sizeof(value));
  appendRow(text, "До конца фазы", "v-pump-remaining", value);
  std::snprintf(value, sizeof(value), "%u с / пауза %u мин",
                static_cast<unsigned>(snapshot.pump_run_seconds),
                static_cast<unsigned>(snapshot.pump_pause_minutes));
  appendRow(text, "Цикл стадии", "v-pump-cycle", value);
  text.append("</dl>\n</section>\n");

  text.append("<section>\n<h2>Датчики</h2>\n<dl>\n");
  if (snapshot.temperature_status == sensors::TempStatus::kOk) {
    formatTemperature(snapshot.temperature_c10, value, sizeof(value));
    appendRow(text, "Температура жидкости", "v-temp", value);
  } else {
    appendRow(text, "Температура жидкости", "v-temp",
              temperatureStatusText(snapshot.temperature_status), "bad");
  }
  if (snapshot.temperature_suspect) {
    formatDuration(snapshot.temperature_grace_remaining_ms, value, sizeof(value));
    appendRow(text, "Предупреждение температуры", "v-temp-grace", value, "bad");
  } else {
    appendRow(text, "Предупреждение температуры", "v-temp-grace", "нет");
  }
  if (snapshot.climate_status == sensors::ClimateStatus::kOk) {
    formatTemperature(snapshot.climate_temperature_c10, value, sizeof(value));
    appendRow(text, "Температура воздуха", "v-climate-temp", value);
    std::snprintf(value, sizeof(value), "%u.%02u %%",
                  static_cast<unsigned>(snapshot.climate_humidity_centi_percent / 100U),
                  static_cast<unsigned>(snapshot.climate_humidity_centi_percent % 100U));
    appendRow(text, "Влажность воздуха", "v-climate-humidity", value);
  } else {
    appendRow(text, "Температура воздуха", "v-climate-temp",
              snapshot.climate_present ? "нет данных" : "датчик не найден", "bad");
    appendRow(text, "Влажность воздуха", "v-climate-humidity", "нет данных", "bad");
  }
  if (snapshot.water_quality.ph_status == sensors::WaterQualityStatus::kOk) {
    std::snprintf(value, sizeof(value), "%u.%03u pH",
                  static_cast<unsigned>(snapshot.water_quality.ph_milli / 1000),
                  static_cast<unsigned>(snapshot.water_quality.ph_milli % 1000));
    appendRow(text, "pH жидкости", "v-water-ph", value);
  } else {
    appendRow(text, "pH жидкости", "v-water-ph",
              waterQualityStatusText(snapshot.water_quality.ph_status), "bad");
  }
  if (snapshot.water_quality.tds_status == sensors::WaterQualityStatus::kOk) {
    std::snprintf(value, sizeof(value), "%u ppm",
                  static_cast<unsigned>(snapshot.water_quality.tds_ppm));
    appendRow(text, "TDS / PPM (шкала 500)", "v-water-ppm", value);
  } else {
    appendRow(text, "TDS / PPM (шкала 500)", "v-water-ppm",
              waterQualityStatusText(snapshot.water_quality.tds_status), "bad");
  }
  appendRow(text, "Состояние температуры воздуха", "v-climate-temp-state",
            climateTemperatureState(snapshot));
  appendRow(text, "Состояние влажности воздуха", "v-climate-humidity-state",
            climateHumidityState(snapshot));
  if (snapshot.climate_suspect) {
    formatDuration(snapshot.climate_grace_remaining_ms, value, sizeof(value));
    appendRow(text, "Окно климата", "v-climate-grace", value, "bad");
  } else {
    appendRow(text, "Окно климата", "v-climate-grace", "нет");
  }
  appendRow(text, "Минимальный уровень", "v-float-min",
            snapshot.float_min_triggered ? "сработал" : "норма",
            snapshot.float_min_triggered ? "bad" : "ok");
  appendRow(text, "Максимальный уровень", "v-float-max",
            snapshot.float_max_triggered ? "сработал" : "норма",
            snapshot.float_max_triggered ? "bad" : nullptr);
  text.append("</dl>\n</section>\n");

  const bool light_known = isDevicePresent(snapshot, 0);
  const bool heater_known = isDevicePresent(snapshot, 1);
  const bool pump_known = isDevicePresent(snapshot, 2);
  const bool rtc_known = isDevicePresent(snapshot, 3);
  text.append("<section>\n<h2>Модули I²C</h2>\n<dl>\n");
  appendRow(text, "Модуль освещения 0x08", "v-i2c-light", i2cDeviceText(light_known),
            light_known ? "ok" : "bad");
  appendRow(text, "Модуль нагрева/компрессора 0x09", "v-i2c-heater", i2cDeviceText(heater_known),
            heater_known ? "ok" : "bad");
  appendRow(text, "Модуль вентиляторов/насоса 0x10", "v-i2c-fan", i2cDeviceText(pump_known),
            pump_known ? "ok" : "bad");
  appendRow(text, "Часы RTC DS1307 0x68", "v-i2c-rtc", i2cDeviceText(rtc_known),
            rtc_known ? "ok" : "bad");
  appendRow(text, "Модуль pH 0x11", "v-i2c-ph", i2cDeviceText(snapshot.water_quality.ph_present),
            snapshot.water_quality.ph_present ? "ok" : "bad");
  appendRow(text, "Модуль TDS 0x12", "v-i2c-tds", i2cDeviceText(snapshot.water_quality.tds_present),
            snapshot.water_quality.tds_present ? "ok" : "bad");
  text.append("</dl>\n</section>\n");

  text.append("<section>\n<h2>Нагрузки</h2>\n<dl>\n");
  appendLoadRow(text, "Освещение", "v-load-light", light_known, snapshot.load_light);
  appendLoadRow(text, "Нагреватель", "v-load-heater", heater_known, snapshot.load_heater);
  appendLoadRow(text, "Вентиляторы", "v-load-fans", pump_known, snapshot.load_fans);
  if (!pump_known) {
    appendRow(text, "Насос", "v-load-pump", "неизвестно", "bad");
  } else if (snapshot.load_pump_pwm == 0) {
    appendRow(text, "Насос", "v-load-pump", "выключен");
  } else {
    std::snprintf(value, sizeof(value), "%u из 4095 (%lu %%)",
                  static_cast<unsigned>(snapshot.load_pump_pwm),
                  static_cast<unsigned long>((static_cast<uint32_t>(snapshot.load_pump_pwm) * 100U +
                                              (relays::kMaxPwmLevel / 2U)) /
                                             relays::kMaxPwmLevel));
    appendRow(text, "Насос", "v-load-pump", value);
  }
  appendLoadRow(text, "Компрессор", "v-load-compressor", heater_known, snapshot.load_compressor);
  if (snapshot.heater_on_elapsed_ms > 0) {
    formatDuration(snapshot.heater_on_elapsed_ms, value, sizeof(value));
    appendRow(text, "Нагреватель работает", "v-heater-on", value);
  } else {
    appendRow(text, "Нагреватель работает", "v-heater-on", "—");
  }
  if (snapshot.heater_pause_remaining_ms > 0) {
    formatDuration(snapshot.heater_pause_remaining_ms, value, sizeof(value));
    appendRow(text, "Пауза нагрева", "v-heater-pause", value);
  } else {
    appendRow(text, "Пауза нагрева", "v-heater-pause", "—");
  }
  if (snapshot.fan_phase_total_ms > 0) {
    formatDuration(snapshot.fan_phase_remaining_ms, value, sizeof(value));
    appendRow(text, "Фаза вентиляторов", "v-fan-timer", value);
  } else {
    appendRow(text, "Фаза вентиляторов", "v-fan-timer", "—");
  }
  text.append("</dl>\n</section>\n");

  text.append("<section>\n<h2>Защита</h2>\n<dl>\n");
  appendRow(text, "Авария низкого уровня", "v-alarm-low",
            snapshot.alarm_low_level ? "защёлкнута" : "нет",
            snapshot.alarm_low_level ? "bad" : "ok");
  appendRow(text, "Перелив", "v-alarm-overflow", snapshot.overflow ? "есть" : "нет",
            snapshot.overflow ? "bad" : nullptr);
  appendRow(text, "Насос разрешён", "v-pump-allowed", yesNoText(snapshot.pump_allowed),
            snapshot.pump_allowed ? "ok" : "bad");
  appendRow(text, "Нагреватель разрешён", "v-heater-allowed", yesNoText(snapshot.heater_allowed),
            snapshot.heater_allowed ? "ok" : "bad");
  appendRow(text, "Автополив", "v-watering", snapshot.watering_allowed ? "разрешён" : "запрещён",
            snapshot.watering_allowed ? "ok" : "bad");
  appendRow(
      text, "Режим нагрузок", "v-loads-safe",
      snapshot.loads_safe_required ? "безопасный режим: нагрузки отключены" : "нормальная работа",
      snapshot.loads_safe_required ? "bad" : nullptr);
  text.append("</dl>\n</section>\n");

  text.append(
      "</main>\n<footer>Обновление раз в секунду. Подробные технические сведения — на "
      "странице «Диагностика».</footer>\n<script>");
  text.append(detail::kMonitorStatusPollScript);
  text.append("</script>\n</body>\n</html>\n");

  length = text.length();
  return text.ok();
}

}  // namespace web
}  // namespace hydro