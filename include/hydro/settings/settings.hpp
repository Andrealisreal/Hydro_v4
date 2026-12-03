#pragma once

#include <cstdint>

namespace hydro {
namespace settings {

/// @brief Версия схемы настроек.
///
/// @details Увеличивается при любом изменении состава или смысла полей.
/// Блок с другой версией не читается: поднимаются значения по умолчанию
/// (план §3.8.5).
constexpr uint16_t kSchemaVersion = 5;

/// @brief Число стадий выращивания (план §3.6.1).
constexpr uint8_t kStageCount = 3;

/// @brief Режим выбора стадии (план §3.6.2).
enum class StageMode : uint8_t {
  kManual = 0,    ///< Стадия задана номером вручную.
  kCalendar = 1,  ///< Стадия считается по календарю от даты начала.
};

/// @brief Режим работы вентиляторов (план §3.4.1).
enum class FanMode : uint8_t {
  kOff = 0,       ///< Выключены постоянно.
  kAlways = 1,    ///< Включены постоянно.
  kPeriodic = 2,  ///< Периодический режим: интервалы вкл/выкл.
};

/// @brief Активный уровень поплавков (вопрос Б5).
///
/// @details Вынесен в настройки, чтобы проверять стендом без перекомпиляции.
enum class FloatPolarity : uint8_t {
  kActiveLow = 0,   ///< Срабатывание = замыкание на GND. По умолчанию.
  kActiveHigh = 1,  ///< Срабатывание = высокий уровень.
};

/// @brief Время суток без даты.
struct TimeOfDay {
  uint8_t hour;    ///< Часы, 0…23.
  uint8_t minute;  ///< Минуты, 0…59.
};

/// @brief Параметры полива одной стадии (план §3.1.1).
struct PumpStage {
  uint16_t run_seconds;    ///< Насос включён, секунды.
  uint16_t pause_minutes;  ///< Пауза между включениями, минуты.
};

/// @brief Полный набор настроек установки.
///
/// @details Только простые типы: структуру можно скопировать под критической
/// секцией и передать в веб. Плавающая точка не используется, температура
/// хранится в десятых долях градуса.
struct Settings {
  uint16_t schema_version;  ///< Версия схемы; сверяется при чтении.

  // Освещение (план §3.2.2). Интервал может пересекать полночь.
  TimeOfDay light_on;
  TimeOfDay light_off;

  // Нагрев (план §3.3.1–3.3.2).
  int16_t heater_setpoint_c10;     ///< Уставка, десятые доли °C.
  uint16_t heater_hysteresis_c10;  ///< Гистерезис, десятые доли °C.
  uint16_t heater_min_pause_s;     ///< Минимальная пауза между включениями, с.

  // Насос: ШИМ формирует модуль 0x10, не МК (AGENTS.md §9.2).
  uint16_t pump_pwm_level;    ///< Уровень ШИМ, 0…4095 (12 бит).
  uint16_t pump_pwm_freq_hz;  ///< Частота ШИМ, Гц.

  // Окно разрешённого автополива (план §3.1.3). Может пересекать полночь.
  TimeOfDay watering_window_start;
  TimeOfDay watering_window_end;

  // Стадии выращивания (план §3.6).
  PumpStage stages[kStageCount];  ///< Параметры полива стадий 1…3.
  StageMode stage_mode;           ///< Ручной выбор или календарь.
  uint8_t manual_stage;           ///< Номер стадии при ручном режиме, 0…2.
  uint8_t stage1_days;            ///< Длительность стадии 1, дни.
  uint8_t stage2_days;            ///< Длительность стадии 2, дни.

  // Дата начала выращивания для календаря.
  uint16_t grow_start_year;
  uint8_t grow_start_month;
  uint8_t grow_start_day;

  // Вентиляторы (план §3.4). ШИМ не используется: только вкл/выкл.
  FanMode fan_mode;
  uint16_t fan_day_on_s;     ///< День: включены, с.
  uint16_t fan_day_off_s;    ///< День: пауза, с.
  uint16_t fan_night_on_s;   ///< Ночь: включены, с.
  uint16_t fan_night_off_s;  ///< Ночь: пауза, с.
  TimeOfDay night_start;     ///< Начало ночи.
  TimeOfDay night_end;       ///< Конец ночи.

  // Поплавки (Б5): полярность у каждого своя — провода и модули бывают разные.
  FloatPolarity float_min_polarity;  ///< Поплавок минимума (GPIO32).
  FloatPolarity float_max_polarity;  ///< Поплавок максимума (GPIO33).

  // Местное время (план §3.7): смещение от UTC для отображения и расписаний.
  int16_t utc_offset_minutes;

  // Оценка климата для оператора: границы хранятся в целых единицах.
  int16_t air_temperature_min_c10;
  int16_t air_temperature_max_c10;
  uint16_t humidity_min_centi_percent;
  uint16_t humidity_max_centi_percent;
};

/// @brief Значения по умолчанию.
///
/// @details Поднимаются, если блок отсутствует, повреждён или имеет неизвестную
/// версию схемы. Значения выбраны безопасными: полив умеренный, нагрев около
/// комнатной температуры, вентиляторы работают периодически.
constexpr Settings kDefaults = {
    kSchemaVersion,                     // schema_version
    {6, 0},                             // свет вкл          06:00   (В3)
    {22, 0},                            // свет выкл         22:00   (В3)
    200,                                // уставка нагрева   20.0 °C (В4)
    10,                                 // гистерезис         1.0 °C (В4)
    300,                                // пауза нагрева      300 с  (В4)
    4095,                               // ШИМ насоса: полная мощность (В7)
    12000,                              // частота ШИМ: максимум модуля 0x10 (В7)
    {6, 0},                             // окно полива с     06:00   (В2)
    {22, 0},                            // окно полива до    22:00   (В2)
    {{20, 480}, {30, 240}, {40, 120}},  // 20с/480м, 30с/240м, 40с/120м (В1)
    StageMode::kManual,                 // выбор стадии вручную      (В6)
    0,                                  // стадия 1                  (В6)
    10,                                 // стадия 1 длится   10 дней (В6)
    20,                                 // стадия 2 длится   20 дней (В6)
    2026,                               // дата начала выращивания   (В6)
    1,                                  //
    1,                                  //
    FanMode::kPeriodic,                 // вентиляторы периодически  (В5)
    60,                                 // день: вкл          60 с   (В5)
    180,                                // день: пауза       180 с   (В5)
    60,                                 // ночь: вкл          60 с   (В5)
    1800,                               // ночь: пауза      1800 с   (В5)
    {22, 0},                            // ночь с            22:00   (В5)
    {6, 0},                             // ночь до           06:00   (В5)
    FloatPolarity::kActiveLow,          // поплавок минимума: активный LOW
    FloatPolarity::kActiveLow,          // поплавок максимума: активный LOW
    240,                                // часовой пояс UTC+4 (по поясу системы)
    180,                                // холодно ниже 18.0 °C
    280,                                // жарко выше 28.0 °C
    4000,                               // сухо ниже 40 %
    7000,                               // влажно выше 70 %
};

/// @brief Полное сравнение наборов настроек.
///
/// @details Используется, чтобы не писать в хранилище, когда значения не
/// изменились (план §3.8.4).
/// @return true, если все поля совпадают.
[[nodiscard]] inline bool operator==(const Settings& lhs, const Settings& rhs) noexcept {
  if (lhs.schema_version != rhs.schema_version) {
    return false;
  }
  if (lhs.light_on.hour != rhs.light_on.hour || lhs.light_on.minute != rhs.light_on.minute) {
    return false;
  }
  if (lhs.light_off.hour != rhs.light_off.hour || lhs.light_off.minute != rhs.light_off.minute) {
    return false;
  }
  if (lhs.heater_setpoint_c10 != rhs.heater_setpoint_c10 ||
      lhs.heater_hysteresis_c10 != rhs.heater_hysteresis_c10 ||
      lhs.heater_min_pause_s != rhs.heater_min_pause_s) {
    return false;
  }
  if (lhs.pump_pwm_level != rhs.pump_pwm_level || lhs.pump_pwm_freq_hz != rhs.pump_pwm_freq_hz) {
    return false;
  }
  if (lhs.watering_window_start.hour != rhs.watering_window_start.hour ||
      lhs.watering_window_start.minute != rhs.watering_window_start.minute) {
    return false;
  }
  if (lhs.watering_window_end.hour != rhs.watering_window_end.hour ||
      lhs.watering_window_end.minute != rhs.watering_window_end.minute) {
    return false;
  }
  for (uint8_t i = 0; i < kStageCount; ++i) {
    if (lhs.stages[i].run_seconds != rhs.stages[i].run_seconds ||
        lhs.stages[i].pause_minutes != rhs.stages[i].pause_minutes) {
      return false;
    }
  }
  if (lhs.stage_mode != rhs.stage_mode || lhs.manual_stage != rhs.manual_stage ||
      lhs.stage1_days != rhs.stage1_days || lhs.stage2_days != rhs.stage2_days) {
    return false;
  }
  if (lhs.grow_start_year != rhs.grow_start_year || lhs.grow_start_month != rhs.grow_start_month ||
      lhs.grow_start_day != rhs.grow_start_day) {
    return false;
  }
  if (lhs.fan_mode != rhs.fan_mode || lhs.fan_day_on_s != rhs.fan_day_on_s ||
      lhs.fan_day_off_s != rhs.fan_day_off_s || lhs.fan_night_on_s != rhs.fan_night_on_s ||
      lhs.fan_night_off_s != rhs.fan_night_off_s) {
    return false;
  }
  if (lhs.night_start.hour != rhs.night_start.hour ||
      lhs.night_start.minute != rhs.night_start.minute) {
    return false;
  }
  if (lhs.night_end.hour != rhs.night_end.hour || lhs.night_end.minute != rhs.night_end.minute) {
    return false;
  }
  return lhs.float_min_polarity == rhs.float_min_polarity &&
         lhs.float_max_polarity == rhs.float_max_polarity &&
         lhs.utc_offset_minutes == rhs.utc_offset_minutes &&
         lhs.air_temperature_min_c10 == rhs.air_temperature_min_c10 &&
         lhs.air_temperature_max_c10 == rhs.air_temperature_max_c10 &&
         lhs.humidity_min_centi_percent == rhs.humidity_min_centi_percent &&
         lhs.humidity_max_centi_percent == rhs.humidity_max_centi_percent;
}

/// @brief Обратное сравнение.
/// @return true, если наборы различаются хотя бы одним полем.
[[nodiscard]] inline bool operator!=(const Settings& lhs, const Settings& rhs) noexcept {
  return !(lhs == rhs);
}

}  // namespace settings
}  // namespace hydro
