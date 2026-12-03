#include "hydro/web/diagnostics_page.hpp"

#include <cstdio>
#include <cstring>

#include "hydro/io/gpio_float_switch.hpp"
#include "hydro/log/log_record.hpp"
#include "hydro/mqtt/mqtt_settings.hpp"
#include "hydro/net/wifi_manager.hpp"
#include "hydro/pump/pump_cycle.hpp"
#include "hydro/relays/loads.hpp"
#include "hydro/sensors/i2c_devices.hpp"
#include "hydro/sensors/line_probe.hpp"
#include "hydro/sensors/temperature.hpp"
#include "hydro/time/time_manager.hpp"
#include "hydro/web/detail/alarm_banner.hpp"
#include "hydro/web/detail/page_assets.hpp"
#include "hydro/web/detail/text_buffer.hpp"

namespace hydro {
namespace web {
namespace {

using detail::TextBuffer;

/// @brief Как линия держится снаружи, по-русски.
///
/// @details Формулировки отвечают на вопрос «что делает цепь», а не «что видит
/// контроллер»: именно это нужно при разборе отказа подтяжки.
const char* wiringText(sensors::LineWiring wiring) noexcept {
  switch (wiring) {
    case sensors::LineWiring::kExternalPullUp:
      return "подтянута к питанию";
    case sensors::LineWiring::kFloating:
      return "ничего не подключено";
    case sensors::LineWiring::kExternalPullDown:
      return "прижата к земле";
  }
  return "неизвестно";
}

/// @brief Приписать строку таблицы «параметр — значение».
/// @param css_class Класс оформления (`ok`, `bad`) либо nullptr.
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

/// @brief Слово для состояния нагрузки.
const char* onOffText(bool on) noexcept {
  return on ? "включено" : "выключено";
}

/// @brief Слово для разрешения.
const char* yesNoText(bool value) noexcept {
  return value ? "да" : "нет";
}

/// @brief Слово для наличия модуля на шине.
const char* presentText(bool present) noexcept {
  return present ? "есть" : "нет";
}

/// @brief Описание исхода измерения температуры для человека.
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

/// @brief Описание состояния шины 1-Wire для человека.
const char* temperatureBusText(sensors::TemperatureBus state) noexcept {
  switch (state) {
    case sensors::TemperatureBus::kOk:
      return "датчик отвечает";
    case sensors::TemperatureBus::kNoPresence:
      return "нет импульса присутствия";
    case sensors::TemperatureBus::kNotEnumerated:
      return "отвечает, но не перечислился";
    case sensors::TemperatureBus::kLineLow:
      return "линия прижата к нулю";
  }
  return "неизвестно";
}

/// @brief Описание достоверности подтяжки линии 1-Wire для человека.
const char* temperatureLineText(sensors::LineState state) noexcept {
  switch (state) {
    case sensors::LineState::kPulledUp:
      return "подтяжка есть";
    case sensors::LineState::kUncertain:
      return "подтяжки нет (обрыв)";
    case sensors::LineState::kHeldLow:
      return "линия прижата к нулю";
  }
  return "неизвестно";
}

/// @brief Техническое имя причины сброса.
const char* resetReasonText(uint8_t reason) noexcept {
  return log::resetReasonName(static_cast<int16_t>(reason));
}

/// @brief Человеческое имя состояния MQTT.
const char* mqttStateText(mqtt::ConnectionState state) noexcept {
  return mqtt::toString(state);
}

/// @brief Техническое имя состояния Wi-Fi.
const char* wifiStateText(net::WifiState state) noexcept {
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

/// @brief Описание фазы цикла полива.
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

/// @brief Записать температуру в десятых долях градуса.
void formatTemperature(int16_t temperature_c10, char* out, size_t capacity) noexcept {
  const bool negative = temperature_c10 < 0;
  const int32_t magnitude = negative ? -static_cast<int32_t>(temperature_c10) : temperature_c10;
  std::snprintf(out, capacity, "%s%ld.%ld °C", negative ? "-" : "",
                static_cast<long>(magnitude / 10), static_cast<long>(magnitude % 10));
}

/// @brief Записать длительность по-русски: «2 мин 10 с».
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

/// @brief Записать дату и время «2026-11-21 02:05:13».
void formatDateTime(uint16_t year, uint8_t month, uint8_t day, uint8_t hour, uint8_t minute,
                    uint8_t second, char* out, size_t capacity) noexcept {
  std::snprintf(out, capacity, "%04u-%02u-%02u %02u:%02u:%02u", static_cast<unsigned>(year),
                static_cast<unsigned>(month), static_cast<unsigned>(day),
                static_cast<unsigned>(hour), static_cast<unsigned>(minute),
                static_cast<unsigned>(second));
}

/// @brief Описание режима вентиляторов.
const char* fanModeText(settings::FanMode mode) noexcept {
  switch (mode) {
    case settings::FanMode::kOff:
      return "выключены";
    case settings::FanMode::kAlways:
      return "постоянно";
    case settings::FanMode::kPeriodic:
      return "периодически";
  }
  return "неизвестно";
}

/// @brief Модуль на шине: индекс устройства в таблице `kI2cDevices`.
bool isDevicePresent(const StatusSnapshot& snapshot, uint8_t index) noexcept {
  return (snapshot.i2c_mask & (1u << index)) != 0;
}

}  // namespace

bool formatDiagnosticsPage(const StatusSnapshot& snapshot, char* out, size_t capacity,
                           size_t& length) noexcept {
  TextBuffer text(out, capacity);
  char value[64];

  text.append(
      "<!DOCTYPE html>\n<html lang=\"ru\">\n<head>\n<meta charset=\"utf-8\">\n"
      "<meta name=\"viewport\" content=\"width=device-width, initial-scale=1\">\n"
      "<meta http-equiv=\"cache-control\" content=\"no-store\">\n"
      "<title>Гидропоника — диагностика</title>\n<style>");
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

  text.append("<main>\n<section>\n<h2>Контроллер</h2>\n<dl>\n");
  std::snprintf(value, sizeof(value), "%u", static_cast<unsigned>(snapshot.reset_reason));
  appendRow(text, "Причина сброса", "v-reset-reason", value);
  appendRow(text, "Расшифровка сброса", "v-reset-reason-text",
            resetReasonText(snapshot.reset_reason));
  std::snprintf(value, sizeof(value), "%lu байт", static_cast<unsigned long>(snapshot.heap_free));
  appendRow(text, "Свободная память", "v-heap", value);
  std::snprintf(value, sizeof(value), "%lu байт",
                static_cast<unsigned long>(snapshot.heap_min_free));
  appendRow(text, "Минимум памяти", "v-heap-min", value);
  text.append("</dl>\n</section>\n");

  // Время и стадия.
  text.append("<section>\n<h2>Время и стадия</h2>\n<dl>\n");
  std::snprintf(value, sizeof(value), "%04u-%02u-%02u %02u:%02u:%02u",
                static_cast<unsigned>(snapshot.year), static_cast<unsigned>(snapshot.month),
                static_cast<unsigned>(snapshot.day), static_cast<unsigned>(snapshot.hour),
                static_cast<unsigned>(snapshot.minute), static_cast<unsigned>(snapshot.second));
  // Недостоверное время — прочерк: нули в дате выглядят как сбой страницы.
  appendRow(text, "Время", "v-time", snapshot.time_reliable ? value : "—");
  // Карантин часов: время ещё достоверно, но источник молчит. Оператор должен
  // видеть, что осталось до остановки автоматики, — иначе отказ выглядит внезапным.
  if (!snapshot.time_reliable) {
    appendRow(text, "Достоверность", "v-time-status", "недостоверно", "bad");
  } else if (snapshot.time_network_fallback) {
    formatDuration(snapshot.time_grace_remaining_ms, value, sizeof(value));
    appendRow(text, "Достоверность", "v-time-status", "работает по NTP-резерву", "bad");
    appendRow(text, "До остановки автоматики", "v-time-grace", value, "bad");
  } else if (snapshot.time_suspect) {
    formatDuration(snapshot.time_grace_remaining_ms, value, sizeof(value));
    appendRow(text, "Достоверность", "v-time-status", "часы молчат, карантин", "bad");
    appendRow(text, "До перехода на NTP", "v-time-grace", value, "bad");
  } else {
    appendRow(text, "Достоверность", "v-time-status", "достоверно", "ok");
  }
  // Время источника и сети показываются по отдельности: по расхождению видно,
  // что часы уходят, — это не то же самое, что «время недостоверно».
  if (!snapshot.has_rtc_time) {
    appendRow(text, "Часы RTC", "v-time-rtc", "нет данных");
  } else if (!snapshot.rtc_time_valid) {
    appendRow(text, "Часы RTC", "v-time-rtc", "значение вне диапазона", "bad");
  } else {
    formatDateTime(snapshot.rtc_year, snapshot.rtc_month, snapshot.rtc_day, snapshot.rtc_hour,
                   snapshot.rtc_minute, snapshot.rtc_second, value, sizeof(value));
    appendRow(text, "Часы RTC", "v-time-rtc", value);
  }
  if (!snapshot.has_network_time) {
    appendRow(text, "Сеть (NTP)", "v-time-net", "сверки не было");
  } else {
    formatDateTime(snapshot.net_year, snapshot.net_month, snapshot.net_day, snapshot.net_hour,
                   snapshot.net_minute, snapshot.net_second, value, sizeof(value));
    appendRow(text, "Сеть (NTP)", "v-time-net", value);

    const int32_t current_delta = snapshot.time_current_delta_seconds;
    if (current_delta == 0) {
      std::snprintf(value, sizeof(value), "совпадает · сверок %lu",
                    static_cast<unsigned long>(snapshot.time_syncs));
    } else {
      const long long magnitude = current_delta < 0 ? -static_cast<long long>(current_delta)
                                                    : static_cast<long long>(current_delta);
      std::snprintf(value, sizeof(value), "%s%lld с · сверок %lu", current_delta > 0 ? "+" : "-",
                    magnitude, static_cast<unsigned long>(snapshot.time_syncs));
    }
    appendRow(text, "Текущее отклонение RTC", "v-time-current-delta", value);

    const int32_t reference_delta = snapshot.time_delta_seconds;
    if (reference_delta == 0) {
      std::snprintf(value, sizeof(value), "совпадает");
    } else {
      const long long magnitude = reference_delta < 0 ? -static_cast<long long>(reference_delta)
                                                      : static_cast<long long>(reference_delta);
      std::snprintf(value, sizeof(value), "%s%lld с", reference_delta > 0 ? "+" : "-", magnitude);
    }
    appendRow(text, "Коррекция при последней сверке", "v-time-delta", value);
  }
  if (snapshot.stage_day > 0) {
    std::snprintf(value, sizeof(value), "%u · день %u", static_cast<unsigned>(snapshot.stage),
                  static_cast<unsigned>(snapshot.stage_day));
  } else {
    std::snprintf(value, sizeof(value), "%u · день —", static_cast<unsigned>(snapshot.stage));
  }
  appendRow(text, "Стадия", "v-stage", value);
  appendRow(text, "Окно полива", "v-window", snapshot.water_window_open ? "открыто" : "закрыто");
  if (snapshot.hold_remaining_ms > 0) {
    // Удержание: автоматика намеренно ничего не включает после старта.
    formatDuration(snapshot.hold_remaining_ms, value, sizeof(value));
    appendRow(text, "Удержание после старта", "v-hold", value, "bad");
  }
  appendRow(text, "Фаза полива", "v-pump-phase", pumpPhaseText(snapshot.pump_phase));
  if (snapshot.pump_held) {
    // Заморозка: таймер фазы стоит, насос выключен. Без этой строки оператор
    // видел бы «пауза» и не понимал, почему остаток не уменьшается.
    appendRow(text, "Полив заморожен", "v-pump-held", "удержание", "bad");
    appendRow(text, "Источник запуска", "v-pump-manual",
              snapshot.pump_manual ? "ручной запуск" : "автоматика");
  }
  // Таймеры: сколько длится фаза и сколько осталось. Настроенные интервалы
  // показываются рядом, чтобы оператор видел, откуда взялись эти числа.
  formatDuration(snapshot.pump_elapsed_ms, value, sizeof(value));
  appendRow(text, "Прошло в фазе", "v-pump-elapsed", value);
  formatDuration(snapshot.pump_remaining_ms, value, sizeof(value));
  appendRow(text, "До конца фазы", "v-pump-remaining", value);
  std::snprintf(value, sizeof(value), "%u с / пауза %u мин",
                static_cast<unsigned>(snapshot.pump_run_seconds),
                static_cast<unsigned>(snapshot.pump_pause_minutes));
  appendRow(text, "Цикл стадии", "v-pump-cycle", value);
  std::snprintf(value, sizeof(value), "сегодня %lu · в окне %lu · всего %lu",
                static_cast<unsigned long>(snapshot.pump_starts_today),
                static_cast<unsigned long>(snapshot.pump_starts_window),
                static_cast<unsigned long>(snapshot.pump_starts_total));
  appendRow(text, "Пуски насоса", "v-pump-starts", value);
  // Фактические длительности прошлых фаз: по ним видно, что цикл начинается с
  // паузы и что пауза действительно выдержана.
  if (snapshot.pump_last_pause_ms > 0) {
    formatDuration(snapshot.pump_last_pause_ms, value, sizeof(value));
    appendRow(text, "Последняя пауза", "v-pump-last-pause", value);
  }
  if (snapshot.pump_last_run_ms > 0) {
    formatDuration(snapshot.pump_last_run_ms, value, sizeof(value));
    appendRow(text, "Последняя работа", "v-pump-last-run", value);
  }
  text.append("</dl>\n</section>\n");

  // Датчики.
  text.append("<section>\n<h2>Датчики</h2>\n<dl>\n");
  if (snapshot.temperature_status == sensors::TempStatus::kOk) {
    formatTemperature(snapshot.temperature_c10, value, sizeof(value));
    appendRow(text, "Температура жидкости", "v-temp", value);
  } else {
    appendRow(text, "Температура жидкости", "v-temp",
              temperatureStatusText(snapshot.temperature_status), "bad");
  }
  // Окно температуры: значение удерживается после сбоя, но достоверность
  // снижена, и через остаток окна нагреватель должен выключиться. Показываем
  // обязательно: без строки можно не заметить, что отказ идёт.
  if (snapshot.temperature_suspect) {
    formatDuration(snapshot.temperature_grace_remaining_ms, value, sizeof(value));
    appendRow(text, "Окно температуры", "v-temp-grace", value, "bad");
  } else {
    appendRow(text, "Окно температуры", "v-temp-grace", "нет");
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
  if (snapshot.climate_suspect) {
    formatDuration(snapshot.climate_grace_remaining_ms, value, sizeof(value));
    appendRow(text, "Окно климата", "v-climate-grace", value, "bad");
  } else {
    appendRow(text, "Окно климата", "v-climate-grace", "нет");
  }
  std::snprintf(value, sizeof(value), "%lu",
                static_cast<unsigned long>(snapshot.temperature_updates));
  appendRow(text, "Измерений температуры", "v-temp-updates", value);
  // Состояние шины нужно при отказе датчика: оно отличает обрыв линии от
  // «датчик есть, но не нашёлся» и не требует осциллографа.
  const bool bus_ok = snapshot.temperature_bus == sensors::TemperatureBus::kOk;
  appendRow(text, "Шина 1-Wire", "v-temp-bus", temperatureBusText(snapshot.temperature_bus),
            bus_ok ? nullptr : "bad");
  std::snprintf(value, sizeof(value), "%u", static_cast<unsigned>(snapshot.temperature_devices));
  appendRow(text, "Датчиков на 1-Wire", "v-temp-devices", value);
  // Достоверность подтяжки, а не просто уровень: пин без подтяжки «висит в
  // воздухе» и тоже читается высоким, поэтому отвалившийся провод выглядел бы
  // как исправная линия.
  const bool line_ok = snapshot.temperature_line_state == sensors::LineState::kPulledUp;
  appendRow(text, "Подтяжка 1-Wire", "v-temp-line",
            temperatureLineText(snapshot.temperature_line_state), line_ok ? nullptr : "bad");
  // Пин виден явно: при переносе провода на другой контакт платы первое, что
  // нужно проверить, — совпадает ли он с тем, что опрашивает прошивка.
  char pin[12];
  std::snprintf(pin, sizeof(pin), "GPIO%u", static_cast<unsigned>(snapshot.temperature_pin));
  appendRow(text, "Пин 1-Wire", "v-temp-pin", pin);
  // Счётчик сбросов отделяет «молчит всегда» от «отвечает через раз»: без него
  // не понять, искать питание датчика или плохой контакт.
  std::snprintf(value, sizeof(value), "%lu из %lu",
                static_cast<unsigned long>(snapshot.temperature_reset_hits),
                static_cast<unsigned long>(snapshot.temperature_reset_tries));
  appendRow(text, "Импульсов присутствия", "v-temp-hits", value,
            snapshot.temperature_reset_tries > 0 && snapshot.temperature_reset_hits == 0 ? "bad"
                                                                                         : nullptr);
  std::snprintf(value, sizeof(value), "%lu",
                static_cast<unsigned long>(snapshot.temperature_search_fails));
  appendRow(text, "Неудачных поисков", "v-temp-search-fails", value);
  // Попытки снять залипание линии: показывают, что прошивка пробовала
  // восстановить шину, а не просто ждала.
  std::snprintf(value, sizeof(value), "%u из %u",
                static_cast<unsigned>(snapshot.temperature_recovery_successes),
                static_cast<unsigned>(snapshot.temperature_recovery_attempts));
  appendRow(text, "Восстановлений линии", "v-temp-recovery", value);
  appendRow(text, "Линия 1-Wire снаружи", "v-temp-wiring",
            wiringText(snapshot.temperature_line_wiring));
  // Прямой путь без ROM-поиска: работает, когда адрес не читается, а присутствие есть.
  std::snprintf(value, sizeof(value), "%lu из %lu",
                static_cast<unsigned long>(snapshot.temperature_direct_hits),
                static_cast<unsigned long>(snapshot.temperature_direct_reads));
  appendRow(text, "Прямых чтений", "v-temp-direct", value);
  // Сырые байты скрэтпада: отличают «датчик ответил» от «линия пустая». При верном
  // CRC и нулевых байтах температуры видно, что преобразование не прошло.
  char scratchpad[3 * 9];
  std::snprintf(scratchpad, sizeof(scratchpad), "%02X%02X%02X%02X%02X%02X%02X%02X%02X",
                static_cast<unsigned>(snapshot.temperature_scratchpad[0]),
                static_cast<unsigned>(snapshot.temperature_scratchpad[1]),
                static_cast<unsigned>(snapshot.temperature_scratchpad[2]),
                static_cast<unsigned>(snapshot.temperature_scratchpad[3]),
                static_cast<unsigned>(snapshot.temperature_scratchpad[4]),
                static_cast<unsigned>(snapshot.temperature_scratchpad[5]),
                static_cast<unsigned>(snapshot.temperature_scratchpad[6]),
                static_cast<unsigned>(snapshot.temperature_scratchpad[7]),
                static_cast<unsigned>(snapshot.temperature_scratchpad[8]));
  appendRow(text, "Скрэтпад", "v-temp-scratchpad", scratchpad);

  // Паразитное питание означает, что вывод питания датчика не подключён: датчик
  // живёт за счёт линии данных, поиск проходит, а преобразование — нет.
  appendRow(text, "Питание датчика", "v-temp-parasite",
            snapshot.temperature_parasite ? "паразитное (нет вывода питания)" : "внешнее",
            snapshot.temperature_parasite ? "bad" : nullptr);
  appendRow(text, "Модуль 0x08 (свет)", "v-i2c-light", presentText(isDevicePresent(snapshot, 0)));
  appendRow(text, "Модуль 0x09 (нагрев)", "v-i2c-heater",
            presentText(isDevicePresent(snapshot, 1)));
  appendRow(text, "Модуль 0x10 (насос)", "v-i2c-fan", presentText(isDevicePresent(snapshot, 2)));
  appendRow(text, "Часы 0x68", "v-i2c-rtc", presentText(isDevicePresent(snapshot, 3)));
  appendRow(text, "pH 0x11", "v-i2c-ph", presentText(snapshot.water_quality.ph_present));
  appendRow(text, "TDS 0x12", "v-i2c-tds", presentText(snapshot.water_quality.tds_present));
  std::snprintf(value, sizeof(value), "%lu", static_cast<unsigned long>(snapshot.i2c_polls));
  appendRow(text, "Опросов шины", "v-i2c-polls", value);
  text.append("</dl>\n</section>\n");

  text.append("<section>\n<h2>Качество воды · pH и TDS</h2>\n<dl>\n");
  appendRow(text, "pH: состояние", "v-water-ph-status",
            sensors::toString(snapshot.water_quality.ph_status));
  appendRow(text, "pH: модуль найден", "v-water-ph-present",
            presentText(snapshot.water_quality.ph_present));
  std::snprintf(value, sizeof(value), "%u.%03u",
                static_cast<unsigned>(snapshot.water_quality.ph_milli / 1000),
                static_cast<unsigned>(snapshot.water_quality.ph_milli % 1000));
  appendRow(text, "pH: текущее", "v-water-ph-value", value);
  appendRow(text, "pH: показания стабильны", "v-water-ph-stable",
            snapshot.water_quality.ph_stable ? "да" : "нет");
  std::snprintf(value, sizeof(value), "%u.%03u / %u.%03u",
                static_cast<unsigned>(snapshot.water_quality.ph_known_milli[0] / 1000),
                static_cast<unsigned>(snapshot.water_quality.ph_known_milli[0] % 1000),
                static_cast<unsigned>(snapshot.water_quality.ph_known_milli[1] / 1000),
                static_cast<unsigned>(snapshot.water_quality.ph_known_milli[1] % 1000));
  appendRow(text, "pH: растворы калибровки", "v-water-ph-known", value);
  std::snprintf(value, sizeof(value), "%u / %u",
                static_cast<unsigned>(snapshot.water_quality.ph_calibration.stage),
                static_cast<unsigned>(snapshot.water_quality.ph_calibration.info));
  appendRow(text, "pH: калибровка (этап/инфо)", "v-water-ph-calibration", value);
  appendRow(text, "pH: результат калибровки", "v-water-ph-calibration-result",
            snapshot.water_quality.ph_calibration.active
                ? "выполняется"
                : (snapshot.water_quality.ph_calibration.result_known
                       ? (snapshot.water_quality.ph_calibration.result_ok ? "успешно" : "ошибка")
                       : "нет результата"));
  std::snprintf(value, sizeof(value), "%u ppm",
                static_cast<unsigned>(snapshot.water_quality.tds_ppm));
  appendRow(text, "TDS: PPM по шкале 500", "v-water-ppm-value", value);
  std::snprintf(value, sizeof(value), "%u ppm",
                static_cast<unsigned>(snapshot.water_quality.tds_module_ppm));
  appendRow(text, "TDS: PPM модуля", "v-water-tds-module", value);
  std::snprintf(value, sizeof(value), "%lu.%03lu мСм/см",
                static_cast<unsigned long>(snapshot.water_quality.tds_ec_milli_mscm / 1000u),
                static_cast<unsigned long>(snapshot.water_quality.tds_ec_milli_mscm % 1000u));
  appendRow(text, "TDS: EC", "v-water-ec", value);
  std::snprintf(value, sizeof(value), "%lu Ом",
                static_cast<unsigned long>(snapshot.water_quality.tds_ro_ohm));
  appendRow(text, "TDS: сопротивление", "v-water-ro", value);
  std::snprintf(value, sizeof(value), "%u Гц · Kp %u.%02u",
                static_cast<unsigned>(snapshot.water_quality.tds_frequency_hz),
                static_cast<unsigned>(snapshot.water_quality.tds_kp_centi / 100),
                static_cast<unsigned>(snapshot.water_quality.tds_kp_centi % 100));
  appendRow(text, "TDS: частота и коэффициент", "v-water-tds-settings", value);
  appendRow(text, "TDS: модуль найден", "v-water-tds-present",
            presentText(snapshot.water_quality.tds_present));
  std::snprintf(value, sizeof(value), "%u / %u",
                static_cast<unsigned>(snapshot.water_quality.tds_calibration.stage),
                static_cast<unsigned>(snapshot.water_quality.tds_calibration.info));
  appendRow(text, "TDS: калибровка (этап/инфо)", "v-water-tds-calibration", value);
  appendRow(text, "TDS: результат калибровки", "v-water-tds-calibration-result",
            snapshot.water_quality.tds_calibration.active
                ? "выполняется"
                : (snapshot.water_quality.tds_calibration.result_known
                       ? (snapshot.water_quality.tds_calibration.result_ok ? "успешно" : "ошибка")
                       : "нет результата"));
  std::snprintf(value, sizeof(value), "%lu / %lu / %lu",
                static_cast<unsigned long>(snapshot.water_quality.reads),
                static_cast<unsigned long>(snapshot.water_quality.updates),
                static_cast<unsigned long>(snapshot.water_quality.failures));
  appendRow(text, "pH/TDS: чтения/успехи/ошибки", "v-water-counters", value);
  text.append("</dl>\n</section>\n");

  // Нагрузки. Если модуль не отвечает, состояние нагрузки неизвестно: писать
  // «включено» по последней команде нельзя (AGENTS.md §9.3.3).
  const bool light_known = isDevicePresent(snapshot, 0);
  const bool heater_known = isDevicePresent(snapshot, 1);
  const bool pump_known = isDevicePresent(snapshot, 2);
  text.append("<section>\n<h2>Нагрузки</h2>\n<dl>\n");
  appendRow(text, "Освещение", "v-load-light",
            light_known ? onOffText(snapshot.load_light) : "неизвестно",
            light_known ? nullptr : "bad");
  appendRow(text, "Нагреватель", "v-load-heater",
            heater_known ? onOffText(snapshot.load_heater) : "неизвестно",
            heater_known ? nullptr : "bad");
  // Таймеры нагрева: сколько длится текущее включение, сколько осталось до
  // снятия паузы и сколько он проработал всего.
  if (snapshot.heater_on_elapsed_ms > 0) {
    formatDuration(snapshot.heater_on_elapsed_ms, value, sizeof(value));
    appendRow(text, "Работает", "v-heater-on", value);
  } else {
    appendRow(text, "Работает", "v-heater-on", "—");
  }
  if (snapshot.heater_pause_remaining_ms > 0) {
    formatDuration(snapshot.heater_pause_remaining_ms, value, sizeof(value));
    appendRow(text, "Пауза нагрева", "v-heater-pause", value);
  } else {
    appendRow(text, "Пауза нагрева", "v-heater-pause", "—");
  }
  formatDuration(snapshot.heater_on_total_ms, value, sizeof(value));
  std::snprintf(value + std::strlen(value), sizeof(value) - std::strlen(value), " · %lu вкл",
                static_cast<unsigned long>(snapshot.heater_on_count));
  appendRow(text, "Нагревал всего", "v-heater-total", value);
  appendRow(text, "Вентиляторы", "v-load-fans",
            pump_known ? onOffText(snapshot.load_fans) : "неизвестно",
            pump_known ? nullptr : "bad");
  if (snapshot.fan_mode != settings::FanMode::kPeriodic) {
    appendRow(text, "Фаза вент.", "v-fan-phase", fanModeText(snapshot.fan_mode));
    appendRow(text, "Таймер вент.", "v-fan-timer", "—");
  } else if (snapshot.fan_phase_total_ms == 0) {
    // Периодический режим без достоверного времени или с нулевым интервалом.
    appendRow(text, "Фаза вент.", "v-fan-phase", "нет фазы", "bad");
    appendRow(text, "Таймер вент.", "v-fan-timer",
              snapshot.fan_on_seconds == 0 ? "интервал 0 с" : "время недостоверно");
  } else {
    appendRow(text, "Фаза вент.", "v-fan-phase", snapshot.load_fans ? "работа" : "пауза");
    formatDuration(snapshot.fan_phase_remaining_ms, value, sizeof(value));
    std::snprintf(value + std::strlen(value), sizeof(value) - std::strlen(value), " · %us/%us",
                  static_cast<unsigned>(snapshot.fan_on_seconds),
                  static_cast<unsigned>(snapshot.fan_off_seconds));
    appendRow(text, "Таймер вент.", "v-fan-timer", value);
  }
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
  appendRow(text, "Компрессор", "v-load-compressor",
            heater_known ? onOffText(snapshot.load_compressor) : "неизвестно",
            heater_known ? nullptr : "bad");
  text.append("</dl>\n</section>\n");

  // Защита.
  text.append("<section>\n<h2>Защита</h2>\n<dl>\n");
  appendRow(text, "Защёлка низкого уровня", "v-alarm-low",
            snapshot.alarm_low_level ? "защёлкнута" : "нет",
            snapshot.alarm_low_level ? "bad" : "ok");
  appendRow(text, "Перелив", "v-alarm-overflow", snapshot.overflow ? "есть" : "нет",
            snapshot.overflow ? "bad" : nullptr);
  // Сырой уровень и трактовка показаны рядом: если вода есть, а «сработал» — либо
  // неверная полярность, либо замыкание входа. По одной трактовке это неразличимо.
  // Номер контакта — в подписи: значение обновляется скриптом и префикс потеряло бы.
  std::snprintf(value, sizeof(value), "%s → %s", snapshot.float_min_raw_high ? "высокий" : "низкий",
                snapshot.float_min_triggered ? "сработал" : "не сработал");
  appendRow(text, "Минимум (GPIO32)", "v-float-min-raw", value,
            snapshot.float_min_triggered ? "bad" : nullptr);
  std::snprintf(value, sizeof(value), "%s → %s", snapshot.float_max_raw_high ? "высокий" : "низкий",
                snapshot.float_max_triggered ? "сработал" : "не сработал");
  appendRow(text, "Максимум (GPIO33)", "v-float-max-raw", value,
            snapshot.float_max_triggered ? "bad" : nullptr);
  appendRow(
      text, "Полярность поплавков", "v-float-polarity",
      snapshot.float_min_active_high || snapshot.float_max_active_high
          ? (snapshot.float_min_active_high && snapshot.float_max_active_high
                 ? "активный HIGH"
                 : (snapshot.float_min_active_high ? "мин HIGH, макс LOW" : "мин LOW, макс HIGH"))
          : "активный LOW");
  // Чем держатся входы снаружи, без внутренней подтяжки платы. Показывает
  // положение переключателя модуля: PULL_DOWN маскируется внутренней подтяжкой.
  std::snprintf(value, sizeof(value), "мин: %s", wiringText(snapshot.float_min_wiring));
  appendRow(text, "GPIO32 снаружи", "v-float-min-wiring", value);
  std::snprintf(value, sizeof(value), "макс: %s", wiringText(snapshot.float_max_wiring));
  appendRow(text, "GPIO33 снаружи", "v-float-max-wiring", value);
  appendRow(text, "Насос разрешён", "v-pump-allowed", yesNoText(snapshot.pump_allowed),
            snapshot.pump_allowed ? "ok" : "bad");
  appendRow(text, "Нагреватель разрешён", "v-heater-allowed", yesNoText(snapshot.heater_allowed),
            snapshot.heater_allowed ? "ok" : "bad");
  appendRow(text, "Автополив", "v-watering", snapshot.watering_allowed ? "разрешён" : "запрещён",
            snapshot.watering_allowed ? "ok" : "bad");
  text.append("</dl>\n</section>\n");

  // Сеть.
  text.append("<section>\n<h2>Wi-Fi и сеть</h2>\n<dl>\n");
  appendRow(text, "Соединение", "v-wifi", snapshot.wifi_connected ? "подключено" : "нет связи",
            snapshot.wifi_connected ? "ok" : "bad");
  appendRow(text, "Состояние автомата", "v-wifi-state", wifiStateText(snapshot.wifi_state));
  appendRow(text, "SSID", "v-ssid", snapshot.ssid);
  if (snapshot.wifi_connected) {
    std::snprintf(value, sizeof(value), "%d дБм", static_cast<int>(snapshot.wifi_rssi));
    appendRow(text, "Сигнал", "v-rssi", value);
  } else {
    appendRow(text, "Сигнал", "v-rssi", "—");
  }
  std::snprintf(value, sizeof(value), "%lu", static_cast<unsigned long>(snapshot.wifi_attempt));
  appendRow(text, "Текущая попытка", "v-wifi-attempt", value);
  std::snprintf(value, sizeof(value), "%lu", static_cast<unsigned long>(snapshot.link_connects));
  appendRow(text, "Подключений", "v-wifi-connects", value);
  std::snprintf(value, sizeof(value), "потерь %lu, последняя %lu мс, худшая %lu мс",
                static_cast<unsigned long>(snapshot.link_disconnects),
                static_cast<unsigned long>(snapshot.link_last_outage_ms),
                static_cast<unsigned long>(snapshot.link_longest_outage_ms));
  appendRow(text, "Статистика канала", "v-link", value);
  appendRow(text, "Последний клиент", "v-web-client", snapshot.web_last_client);
  text.append("</dl>\n</section>\n");

  // Память, журнал и файловая система.
  text.append("<section>\n<h2>Память, журнал и LittleFS</h2>\n<dl>\n");
  std::snprintf(value, sizeof(value), "%lu байт",
                static_cast<unsigned long>(snapshot.log_file_bytes));
  appendRow(text, "Файл журнала", "v-log-file-bytes", value);
  std::snprintf(value, sizeof(value), "%lu", static_cast<unsigned long>(snapshot.log_file_dropped));
  appendRow(text, "Ошибок записи журнала", "v-log-file-dropped", value);
  std::snprintf(value, sizeof(value), "%lu",
                static_cast<unsigned long>(snapshot.log_file_rotations));
  appendRow(text, "Ротаций журнала", "v-log-file-rotations", value);
  std::snprintf(value, sizeof(value), "%lu байт",
                static_cast<unsigned long>(snapshot.fs_free_bytes));
  appendRow(text, "Свободно LittleFS", "v-fs-free", value);
  std::snprintf(value, sizeof(value), "%lu · вытеснено %lu · подавлено %lu",
                static_cast<unsigned long>(snapshot.log_accepted),
                static_cast<unsigned long>(snapshot.log_dropped),
                static_cast<unsigned long>(snapshot.log_suppressed));
  appendRow(text, "Журнал", "v-log", value);
  text.append("</dl>\n</section>\n");

  // MQTT без пароля и других секретов.
  text.append("<section>\n<h2>MQTT TLS</h2>\n<dl>\n");
  appendRow(text, "Состояние", "v-mqtt-state", mqttStateText(snapshot.mqtt.state));
  appendRow(text, "Включён", "v-mqtt-enabled", snapshot.mqtt.enabled ? "да" : "нет");
  appendRow(text, "Брокер", "v-mqtt-host", snapshot.mqtt.host);
  std::snprintf(value, sizeof(value), "%u", static_cast<unsigned>(snapshot.mqtt.port));
  appendRow(text, "Порт TLS", "v-mqtt-port", value);
  appendRow(text, "Пользователь", "v-mqtt-username", snapshot.mqtt.username);
  appendRow(text, "Пароль сохранён", "v-mqtt-password", snapshot.mqtt.has_password ? "да" : "нет");
  appendRow(text, "Идентификатор", "v-mqtt-device", snapshot.mqtt.device_id);
  appendRow(text, "Корневой топик", "v-mqtt-topic", snapshot.mqtt.root_topic);
  std::snprintf(value, sizeof(value), "%lu", static_cast<unsigned long>(snapshot.mqtt.reconnects));
  appendRow(text, "Переподключений", "v-mqtt-reconnects", value);
  std::snprintf(value, sizeof(value), "%lu",
                static_cast<unsigned long>(snapshot.mqtt.publish_failures));
  appendRow(text, "Ошибок публикации", "v-mqtt-publish-failures", value);
  std::snprintf(value, sizeof(value), "%lu",
                static_cast<unsigned long>(snapshot.mqtt.last_publish_ms));
  appendRow(text, "Последняя публикация, ms", "v-mqtt-last-publish", value);
  std::snprintf(value, sizeof(value), "%ld", static_cast<long>(snapshot.mqtt.last_connect_error));
  appendRow(text, "Последняя ошибка MQTT", "v-mqtt-connect-error", value);
  std::snprintf(value, sizeof(value), "%ld", static_cast<long>(snapshot.mqtt.last_tls_error));
  appendRow(text, "Последняя ошибка TLS", "v-mqtt-tls-error", value);
  text.append("</dl>\n</section>\n");

  // Веб и индикация.
  text.append("<section>\n<h2>Веб и индикация</h2>\n<dl>\n");
  std::snprintf(value, sizeof(value), "%lu", static_cast<unsigned long>(snapshot.web_requests));
  appendRow(text, "HTTP-запросов", "v-web-requests", value);
  std::snprintf(value, sizeof(value), "%lu", static_cast<unsigned long>(snapshot.web_truncated));
  appendRow(text, "Обрезанных ответов", "v-web-truncated", value,
            snapshot.web_truncated == 0 ? nullptr : "bad");
  appendRow(text, "Светодиод", "v-led", snapshot.led_on ? "горит" : "выключен");
  text.append("</dl>\n</section>\n");

  text.append(
      "</main>\n<footer>Обновление раз в секунду. Страница не требует интернета и внешних "
      "ресурсов.</footer>\n<script>");
  text.append(detail::kStatusPollScript);
  text.append("</script>\n</body>\n</html>\n");

  length = text.length();
  return text.ok();
}

}  // namespace web
}  // namespace hydro