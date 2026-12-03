#include "hydro/web/settings_page.hpp"

#include <cstdio>
#include <cstring>

#include "hydro/web/detail/alarm_banner.hpp"
#include "hydro/web/detail/page_assets.hpp"
#include "hydro/web/detail/text_buffer.hpp"

namespace hydro {
namespace web {
namespace {

using detail::TextBuffer;
using settings::FieldId;

/// @brief Вариант выпадающего списка.
struct SelectOption {
  const char* value;  ///< Значение, уходящее в форму.
  const char* label;  ///< Текст для оператора.
};

/// @brief Приписать строку формы «подпись — поле ввода».
void appendField(TextBuffer& text, const char* label, const char* name, const char* type,
                 const char* value, const char* attributes, const char* hint) noexcept {
  text.append("<label class=\"field\"><span>");
  text.append(label);
  text.append("</span><input type=\"");
  text.append(type);
  text.append("\" name=\"");
  text.append(name);
  text.append("\" value=\"");
  text.append(value);
  text.append("\"");
  if (attributes != nullptr && attributes[0] != '\0') {
    text.append(" ");
    text.append(attributes);
  }
  text.append(" required></label>\n");
  if (hint != nullptr && hint[0] != '\0') {
    text.append("<p class=\"hint\">");
    text.append(hint);
    text.append("</p>\n");
  }
}

/// @brief Приписать выпадающий список.
void appendSelect(TextBuffer& text, const char* label, const char* name,
                  const SelectOption* options, uint8_t count, const char* selected) noexcept {
  text.append("<label class=\"field\"><span>");
  text.append(label);
  text.append("</span><select name=\"");
  text.append(name);
  text.append("\">");
  for (uint8_t index = 0; index < count; ++index) {
    text.append("<option value=\"");
    text.append(options[index].value);
    text.append("\"");
    if (selected != nullptr && std::strcmp(options[index].value, selected) == 0) {
      text.append(" selected");
    }
    text.append(">");
    text.append(options[index].label);
    text.append("</option>");
  }
  text.append("</select></label>\n");
}

/// @brief Записать время суток в формате формы: «06:00».
void formatTime(const settings::TimeOfDay& value, char* out, size_t capacity) noexcept {
  std::snprintf(out, capacity, "%02u:%02u", static_cast<unsigned>(value.hour),
                static_cast<unsigned>(value.minute));
}

/// @brief Записать температуру в десятых долях: «20.0», «-1.5».
void formatTenths(int16_t tenths, char* out, size_t capacity) noexcept {
  const bool negative = tenths < 0;
  const int32_t magnitude = negative ? -static_cast<int32_t>(tenths) : tenths;
  std::snprintf(out, capacity, "%s%ld.%ld", negative ? "-" : "", static_cast<long>(magnitude / 10),
                static_cast<long>(magnitude % 10));
}

/// @brief Записать дату начала выращивания: «2026-01-01».
void formatDate(const settings::Settings& current, char* out, size_t capacity) noexcept {
  std::snprintf(out, capacity, "%04u-%02u-%02u", static_cast<unsigned>(current.grow_start_year),
                static_cast<unsigned>(current.grow_start_month),
                static_cast<unsigned>(current.grow_start_day));
}

const char* stageModeValue(settings::StageMode mode) noexcept {
  return mode == settings::StageMode::kCalendar ? "calendar" : "manual";
}

const char* fanModeValue(settings::FanMode mode) noexcept {
  switch (mode) {
    case settings::FanMode::kOff:
      return "off";
    case settings::FanMode::kAlways:
      return "always";
    case settings::FanMode::kPeriodic:
      return "periodic";
  }
  return "periodic";
}

const char* polarityValue(settings::FloatPolarity polarity) noexcept {
  return polarity == settings::FloatPolarity::kActiveHigh ? "high" : "low";
}

const char* calibrationText(const sensors::CalibrationSnapshot& calibration) noexcept {
  if (calibration.active) {
    return "выполняется";
  }
  if (!calibration.result_known) {
    return "не запускалась";
  }
  return calibration.result_ok ? "завершена успешно" : "завершена с ошибкой";
}

void formatPhReading(const sensors::WaterQualitySnapshot& quality, char* out,
                     size_t capacity) noexcept {
  if (quality.ph_status != sensors::WaterQualityStatus::kOk) {
    std::snprintf(out, capacity, "%s",
                  quality.ph_status == sensors::WaterQualityStatus::kDisconnected
                      ? "модуль не найден"
                      : "нет данных");
    return;
  }
  std::snprintf(out, capacity, "%u.%03u pH", static_cast<unsigned>(quality.ph_milli / 1000),
                static_cast<unsigned>(quality.ph_milli % 1000));
}

void formatTdsReading(const sensors::WaterQualitySnapshot& quality, char* out,
                      size_t capacity) noexcept {
  if (quality.tds_status != sensors::WaterQualityStatus::kOk) {
    std::snprintf(out, capacity, "%s",
                  quality.tds_status == sensors::WaterQualityStatus::kDisconnected
                      ? "модуль не найден"
                      : "нет данных");
    return;
  }
  std::snprintf(out, capacity, "%u ppm · EC %lu.%03lu мСм/см",
                static_cast<unsigned>(quality.tds_ppm),
                static_cast<unsigned long>(quality.tds_ec_milli_mscm / 1000U),
                static_cast<unsigned long>(quality.tds_ec_milli_mscm % 1000U));
}

const char* phStabilityText(const sensors::WaterQualitySnapshot& quality) noexcept {
  if (quality.ph_status != sensors::WaterQualityStatus::kOk) {
    return "нет данных";
  }
  return quality.ph_stable ? "да" : "нет";
}

}  // namespace

const char* settingsFieldLabel(settings::FieldId field) noexcept {
  switch (field) {
    case FieldId::kNone:
      return "набор настроек";
    case FieldId::kSchemaVersion:
      return "версия схемы";
    case FieldId::kLightOn:
      return "освещение: включение";
    case FieldId::kLightOff:
      return "освещение: выключение";
    case FieldId::kLightInterval:
      return "интервал освещения";
    case FieldId::kHeaterSetpoint:
      return "уставка нагрева";
    case FieldId::kHeaterHysteresis:
      return "гистерезис нагрева";
    case FieldId::kHeaterMinPause:
      return "минимальная пауза нагрева";
    case FieldId::kPumpPwmLevel:
      return "уровень ШИМ насоса";
    case FieldId::kPumpPwmFrequency:
      return "частота ШИМ насоса";
    case FieldId::kWateringWindowStart:
      return "окно полива: начало";
    case FieldId::kWateringWindowEnd:
      return "окно полива: окончание";
    case FieldId::kWateringWindow:
      return "границы окна полива";
    case FieldId::kStageRunSeconds:
      return "длительность полива стадии";
    case FieldId::kStagePauseMinutes:
      return "пауза между поливами";
    case FieldId::kStageMode:
      return "режим выбора стадии";
    case FieldId::kManualStage:
      return "номер стадии";
    case FieldId::kStage1Days:
      return "длительность стадии 1";
    case FieldId::kStage2Days:
      return "длительность стадии 2";
    case FieldId::kGrowStartDate:
      return "дата начала выращивания";
    case FieldId::kFanMode:
      return "режим вентиляторов";
    case FieldId::kFanDayIntervals:
      return "дневные интервалы вентиляторов";
    case FieldId::kFanNightIntervals:
      return "ночные интервалы вентиляторов";
    case FieldId::kNightWindow:
      return "границы ночи";
    case FieldId::kFloatMinPolarity:
      return "полярность поплавка минимума";
    case FieldId::kFloatMaxPolarity:
      return "полярность поплавка максимума";
    case FieldId::kUtcOffset:
      return "часовой пояс";
    case FieldId::kAirTemperatureRange:
      return "границы температуры воздуха";
    case FieldId::kHumidityRange:
      return "границы влажности воздуха";
  }
  return "набор настроек";
}

void formatFieldRejection(settings::FieldId field, char* out, size_t capacity) noexcept {
  std::snprintf(out, capacity, "Сохранение отклонено: %s. Проверьте значение.",
                settingsFieldLabel(field));
}
bool formatSettingsPage(const StatusSnapshot& snapshot, const char* notice, bool notice_ok,
                        char* out, size_t capacity, size_t& length) noexcept {
  TextBuffer text(out, capacity);
  char value[64];
  char label[48];
  char name[24];
  const settings::Settings& current = snapshot.settings;

  text.append(
      "<!DOCTYPE html>\n<html lang=\"ru\">\n<head>\n<meta charset=\"utf-8\">\n"
      "<meta name=\"viewport\" content=\"width=device-width, initial-scale=1\">\n"
      "<meta http-equiv=\"cache-control\" content=\"no-store\">\n"
      "<title>Гидропоника — настройки</title>\n<style>");
  text.append(detail::kPageCss);
  text.append(
      "</style>\n</head>\n<body>\n<header>\n<h1>Настройки</h1>\n<div class=\"meta\">прошивка ");
  text.append(snapshot.firmware);
  text.append(" · веб ");
  text.append(snapshot.web_version);
  text.append(" · <span id=\"v-ip\">");
  text.append(snapshot.ip);
  text.append("</span></div>\n");
  text.append(detail::kPageNav);
  text.append("\n</header>\n");
  detail::appendAlarmBanner(text, snapshot);

  if (notice != nullptr && notice[0] != '\0') {
    text.append("<div class=\"notice ");
    text.append(notice_ok ? "ok" : "bad");
    text.append("\">");
    text.append(notice);
    text.append("</div>\n");
  }

  text.append(
      "<main><form class=\"grid\" method=\"post\" action=\"/api/settings\" "
      "enctype=\"text/plain\" accept-charset=\"utf-8\">\n");

  // Освещение.
  text.append("<section>\n<h2>Освещение</h2>\n");
  formatTime(current.light_on, value, sizeof(value));
  appendField(text, "Включение", "light_on", "time", value, nullptr, nullptr);
  formatTime(current.light_off, value, sizeof(value));
  appendField(text, "Выключение", "light_off", "time", value, nullptr,
              "Интервал может пересекать полночь.");
  text.append("</section>\n");

  // Калибровка качества воды. Этапы запускаются отдельно: контроллер не
  // блокирует HTTP во время стабилизации раствора.
  text.append("<section>\n<h2>Калибровка pH</h2>\n");
  text.append(
      "<p class=\"hint\">Опустите щуп в раствор, дождитесь стабильного показания и запускайте "
      "этап. "
      "После завершения первого этапа промойте щуп перед вторым.</p>\n");
  appendField(text, "pH для этапа 1", "ph_value_1", "number", "4.00",
              "step=\"0.001\" min=\"0\" max=\"14\"",
              "Обычно этап 1 выполняют в pH 4.00, этап 2 — в pH 9.18.");
  appendField(text, "pH для этапа 2", "ph_value_2", "number", "9.18",
              "step=\"0.001\" min=\"0\" max=\"14\"", nullptr);
  formatPhReading(snapshot.water_quality, value, sizeof(value));
  text.append("<p class=\"hint\">Текущее показание: <strong id=\"v-ph-current\">");
  text.append(value);
  text.append("</strong> · стабильно: <span id=\"v-ph-stable\">");
  text.append(phStabilityText(snapshot.water_quality));
  text.append("</span></p>\n");
  text.append(
      "<div class=\"row\"><span class=\"name\">Этап 1</span><button type=\"button\" "
      "onclick=\"calibrate('ph',1,this,'ph_value_1')\">Запустить</button><span "
      "id=\"v-ph-cal-1\"></span></div>\n");
  text.append(
      "<div class=\"row\"><span class=\"name\">Этап 2</span><button type=\"button\" "
      "onclick=\"calibrate('ph',2,this,'ph_value_2')\">Запустить</button><span "
      "id=\"v-ph-cal-2\"></span></div>\n");
  text.append("<p class=\"hint\" id=\"v-ph-calibration\">Состояние: ");
  text.append(calibrationText(snapshot.water_quality.ph_calibration));
  text.append("</p>\n</section>\n");

  text.append("<section>\n<h2>Калибровка TDS</h2>\n");
  text.append(
      "<p class=\"hint\">Шкала 500: значение PPM рассчитывается как EC × 500. "
      "Используйте растворы с известной концентрацией и промывайте щуп между этапами.</p>\n");
  appendField(text, "PPM для этапа 1", "tds_value_1", "number", "500", "min=\"0\" max=\"10000\"",
              "Обычно этапы выполняют в растворах 500 и 1500 ppm.");
  appendField(text, "PPM для этапа 2", "tds_value_2", "number", "1500", "min=\"0\" max=\"10000\"",
              nullptr);
  formatTdsReading(snapshot.water_quality, value, sizeof(value));
  text.append("<p class=\"hint\">Текущее показание: <strong id=\"v-tds-current\">");
  text.append(value);
  text.append("</strong></p>\n");
  text.append(
      "<div class=\"row\"><span class=\"name\">Этап 1</span><button type=\"button\" "
      "onclick=\"calibrate('tds',1,this,'tds_value_1')\">Запустить</button><span "
      "id=\"v-tds-cal-1\"></span></div>\n");
  text.append(
      "<div class=\"row\"><span class=\"name\">Этап 2</span><button type=\"button\" "
      "onclick=\"calibrate('tds',2,this,'tds_value_2')\">Запустить</button><span "
      "id=\"v-tds-cal-2\"></span></div>\n");
  text.append("<p class=\"hint\" id=\"v-tds-calibration\">Состояние: ");
  text.append(calibrationText(snapshot.water_quality.tds_calibration));
  text.append("</p>\n</section>\n");

  // Оценка климата.
  text.append("<section>\n<h2>Оценка климата</h2>\n");
  formatTenths(current.air_temperature_min_c10, value, sizeof(value));
  appendField(text, "Холодно ниже, °C", "air_temperature_min_c", "number", value, "step=\"0.1\"",
              "Ниже этого значения монитор показывает «холодно».");
  formatTenths(current.air_temperature_max_c10, value, sizeof(value));
  appendField(text, "Жарко выше, °C", "air_temperature_max_c", "number", value, "step=\"0.1\"",
              "Выше этого значения монитор показывает «жарко».");
  std::snprintf(value, sizeof(value), "%u",
                static_cast<unsigned>(current.humidity_min_centi_percent / 100U));
  appendField(text, "Сухо ниже, %", "humidity_min_percent", "number", value,
              "min=\"0\" max=\"100\"", "Ниже этого значения монитор показывает «сухо».");
  std::snprintf(value, sizeof(value), "%u",
                static_cast<unsigned>(current.humidity_max_centi_percent / 100U));
  appendField(text, "Влажно выше, %", "humidity_max_percent", "number", value,
              "min=\"0\" max=\"100\"", "Выше этого значения монитор показывает «влажно».");
  text.append(
      "<p class=\"hint\">Между границами состояние считается нормальным.</p>\n</section>\n");

  // Нагрев.
  text.append("<section>\n<h2>Нагрев</h2>\n");
  formatTenths(current.heater_setpoint_c10, value, sizeof(value));
  appendField(text, "Уставка, °C", "heater_setpoint_c", "number", value, "step=\"0.1\"", nullptr);
  formatTenths(current.heater_hysteresis_c10, value, sizeof(value));
  appendField(text, "Гистерезис, °C", "heater_hysteresis_c", "number", value, "step=\"0.1\"",
              "Нулевой гистерезис запрещён: реле дребезжит.");
  std::snprintf(value, sizeof(value), "%u", static_cast<unsigned>(current.heater_min_pause_s));
  appendField(text, "Минимальная пауза, с", "heater_min_pause_s", "number", value,
              "min=\"30\" max=\"3600\"", nullptr);
  text.append("</section>\n");

  // Насос.
  text.append("<section>\n<h2>Насос</h2>\n");
  std::snprintf(value, sizeof(value), "%u", static_cast<unsigned>(current.pump_pwm_level));
  appendField(text, "Уровень ШИМ (0…4095)", "pump_pwm_level", "number", value,
              "min=\"0\" max=\"4095\"", "0 — полив отключён.");
  std::snprintf(value, sizeof(value), "%u", static_cast<unsigned>(current.pump_pwm_freq_hz));
  appendField(text, "Частота ШИМ, Гц", "pump_pwm_freq_hz", "number", value,
              "min=\"1\" max=\"12000\"",
              "Модуль 0x10 принимает до 11999 Гц; большее значение приводится к пределу.");
  text.append("</section>\n");

  // Окно полива.
  text.append("<section>\n<h2>Окно полива</h2>\n");
  formatTime(current.watering_window_start, value, sizeof(value));
  appendField(text, "Начало", "watering_start", "time", value, nullptr, nullptr);
  formatTime(current.watering_window_end, value, sizeof(value));
  appendField(text, "Окончание", "watering_end", "time", value, nullptr,
              "Автополив только внутри окна; окно может пересекать полночь.");
  text.append("</section>\n");
  // Стадии полива.
  text.append("<section>\n<h2>Стадии полива</h2>\n");
  for (uint8_t index = 0; index < settings::kStageCount; ++index) {
    const unsigned number = static_cast<unsigned>(index) + 1U;
    std::snprintf(label, sizeof(label), "Стадия %u: работа, с", number);
    std::snprintf(name, sizeof(name), "stage%u_run_s", number);
    std::snprintf(value, sizeof(value), "%u",
                  static_cast<unsigned>(current.stages[index].run_seconds));
    appendField(text, label, name, "number", value, "min=\"1\" max=\"3600\"", nullptr);

    std::snprintf(label, sizeof(label), "Стадия %u: пауза, мин", number);
    std::snprintf(name, sizeof(name), "stage%u_pause_min", number);
    std::snprintf(value, sizeof(value), "%u",
                  static_cast<unsigned>(current.stages[index].pause_minutes));
    appendField(text, label, name, "number", value, "min=\"1\" max=\"1440\"", nullptr);
  }
  text.append("<p class=\"hint\">Работа 1…3600 с, пауза 1…1440 мин.</p>\n");
  text.append("</section>\n");

  // Выбор стадии.
  static const SelectOption kStageModes[] = {{"manual", "Ручной"}, {"calendar", "Календарь"}};
  text.append("<section>\n<h2>Выбор стадии</h2>\n");
  appendSelect(text, "Режим", "stage_mode", kStageModes, 2, stageModeValue(current.stage_mode));
  std::snprintf(value, sizeof(value), "%u", static_cast<unsigned>(current.manual_stage) + 1U);
  appendField(text, "Номер стадии (1…3)", "manual_stage", "number", value, "min=\"1\" max=\"3\"",
              nullptr);
  std::snprintf(value, sizeof(value), "%u", static_cast<unsigned>(current.stage1_days));
  appendField(text, "Стадия 1, дней", "stage1_days", "number", value, "min=\"1\" max=\"60\"",
              nullptr);
  std::snprintf(value, sizeof(value), "%u", static_cast<unsigned>(current.stage2_days));
  appendField(text, "Стадия 2, дней", "stage2_days", "number", value, "min=\"1\" max=\"60\"",
              nullptr);
  formatDate(current, value, sizeof(value));
  appendField(text, "Дата начала выращивания", "grow_start", "date", value, nullptr,
              "В ручном режиме стадия задаётся номером, в календарном — считается от даты.");
  text.append("</section>\n");

  // Вентиляторы.
  static const SelectOption kFanModes[] = {
      {"off", "Выключены"}, {"always", "Постоянно"}, {"periodic", "Периодически"}};
  text.append("<section>\n<h2>Вентиляторы</h2>\n");
  appendSelect(text, "Режим", "fan_mode", kFanModes, 3, fanModeValue(current.fan_mode));
  std::snprintf(value, sizeof(value), "%u", static_cast<unsigned>(current.fan_day_on_s));
  appendField(text, "День: включены, с", "fan_day_on_s", "number", value, "min=\"10\" max=\"3600\"",
              nullptr);
  std::snprintf(value, sizeof(value), "%u", static_cast<unsigned>(current.fan_day_off_s));
  appendField(text, "День: пауза, с", "fan_day_off_s", "number", value, "min=\"10\" max=\"3600\"",
              nullptr);
  std::snprintf(value, sizeof(value), "%u", static_cast<unsigned>(current.fan_night_on_s));
  appendField(text, "Ночь: включены, с", "fan_night_on_s", "number", value,
              "min=\"10\" max=\"3600\"", nullptr);
  std::snprintf(value, sizeof(value), "%u", static_cast<unsigned>(current.fan_night_off_s));
  appendField(text, "Ночь: пауза, с", "fan_night_off_s", "number", value, "min=\"10\" max=\"3600\"",
              nullptr);
  formatTime(current.night_start, value, sizeof(value));
  appendField(text, "Ночь с", "night_start", "time", value, nullptr, nullptr);
  formatTime(current.night_end, value, sizeof(value));
  appendField(text, "Ночь до", "night_end", "time", value, nullptr,
              "Интервалы 10…3600 с, только для периодического режима.");
  text.append("</section>\n");

  // Поплавки.
  static const SelectOption kPolarities[] = {{"low", "Активный LOW"}, {"high", "Активный HIGH"}};
  text.append("<section>\n<h2>Поплавки</h2>\n");
  appendSelect(text, "Минимум (GPIO32)", "float_min_polarity", kPolarities, 2,
               polarityValue(current.float_min_polarity));
  appendSelect(text, "Максимум (GPIO33)", "float_max_polarity", kPolarities, 2,
               polarityValue(current.float_max_polarity));
  text.append(
      "<p class=\"hint\">Срабатывание при замыкании на GND — активный LOW. У каждого поплавка "
      "своя настройка: провода и модули на стенде бывают разные.</p>\n");
  text.append("</section>\n");

  // Время.
  text.append("<section>\n<h2>Время</h2>\n");
  std::snprintf(value, sizeof(value), "%d", static_cast<int>(current.utc_offset_minutes));
  appendField(text, "Часовой пояс, минуты", "utc_offset_minutes", "number", value,
              "min=\"-720\" max=\"840\"",
              "240 = UTC+4. Получасовые пояса поддерживаются: UTC+5:30 — 330.");
  text.append("</section>\n");

  text.append("<div class=\"submit\"><button type=\"submit\">Сохранить</button></div>\n");
  text.append(
      "</form></main>\n<footer>Настройки сохраняются целиком: неверное значение отклоняет весь "
      "набор, остальные параметры не меняются. Калибровка запускается отдельной заявкой "
      "и не изменяет расписания.</footer>\n<script>function calibrationText(c){if(!c){return 'нет "
      "данных';}"
      "if(c.active){return 'выполняется, этап '+c.stage;}"
      "if(!c.result_known){return 'не запускалась';}return c.result_ok?'завершена "
      "успешно':'ошибка';}"
      "function updateCalibration(j){var q=j.water_quality||{};"
      "var p=q.ph||{},t=q.tds||{};var pn=document.getElementById('v-ph-calibration');"
      "var tn=document.getElementById('v-tds-calibration');if(pn){pn.textContent='Состояние: "
      "'+calibrationText(p);}"
      "if(tn){tn.textContent='Состояние: '+calibrationText(t);}"
      "var "
      "pc=document.getElementById('v-ph-current');if(pc){pc.textContent=p.status==='ok'&&p.milli!="
      "null?"
      "(p.milli/1000).toFixed(3)+' pH':(p.status==='disconnected'?'модуль не найден':'нет "
      "данных');}"
      "var "
      "ps=document.getElementById('v-ph-stable');if(ps){ps.textContent=p.status==='ok'?(p.stable?'"
      "да':'нет'):'нет данных';}"
      "var "
      "tc=document.getElementById('v-tds-current');if(tc){tc.textContent=t.status==='ok'&&t.ppm!="
      "null?"
      "t.ppm+' ppm'+(t.ec_milli_mscm!=null?' · EC '+(t.ec_milli_mscm/1000).toFixed(3)+' мСм/см':'')"
      ":(t.status==='disconnected'?'модуль не найден':'нет данных');}"
      "var p1=document.getElementById('v-ph-cal-1'),p2=document.getElementById('v-ph-cal-2');"
      "var t1=document.getElementById('v-tds-cal-1'),t2=document.getElementById('v-tds-cal-2');"
      "if(p1){p1.textContent=p.calibration&&p.calibration.stage===1?' выполняется':'';}"
      "if(p2){p2.textContent=p.calibration&&p.calibration.stage===2?' выполняется':'';}"
      "if(t1){t1.textContent=t.calibration&&t.calibration.stage===1?' выполняется':'';}"
      "if(t2){t2.textContent=t.calibration&&t.calibration.stage===2?' выполняется':'';}}"
      "function calibrate(channel,stage,button,name){"
      "var value=button.closest('section').querySelector('input[name=\\\"'+name+'\\\"]').value;"
      "var "
      "body='channel='+encodeURIComponent(channel)+'\\n'+'stage='+stage+'\\n'+'value='+"
      "encodeURIComponent(value);"
      "button.disabled=true;fetch('/api/water-quality/"
      "calibration',{method:'POST',headers:{'Content-Type':'text/plain'},body:body})"
      ".then(function(r){return "
      "r.text();}).then(function(){button.disabled=false;window.location.reload();})"
      ".catch(function(){button.disabled=false;});}"
      "if(window.fetch){window.setInterval(function(){fetch('/api/"
      "status',{cache:'no-store'}).then(function(r){return "
      "r.json();}).then(updateCalibration).catch(function(){});},1000);}"
      "</script>\n</body>\n</html>\n");

  length = text.length();
  return text.ok();
}

}  // namespace web
}  // namespace hydro
