#pragma once

#include <cstdint>

#include "hydro/relays/loads.hpp"

namespace hydro {
namespace safety {

/// @brief Показание поплавка.
enum class FloatReading : uint8_t {
  kInactive = 0,    ///< Поплавок не сработал.
  kActive = 1,      ///< Поплавок сработал.
  kUnreliable = 2,  ///< Достоверных данных нет; трактуется как авария.
};

/// @brief Входы правил безопасности на текущем проходе.
struct SafetyInput {
  FloatReading level_min;     ///< Поплавок минимума: срабатывание = низкий уровень.
  FloatReading level_max;     ///< Поплавок максимума: срабатывание = перелив.
  bool temperature_valid;     ///< Температура жидкости достоверна.
  bool time_valid;            ///< Время достоверно.
  bool critical_i2c_failure;  ///< Потерян модуль 0x09 или 0x10.
};

/// @brief Решение правил безопасности.
struct SafetyVerdict {
  bool low_level_latched;    ///< Авария низкого уровня защёлкнута.
  bool overflow;             ///< Перелив сейчас: только информация.
  bool pump_allowed;         ///< Насос разрешён (ложь при защёлке).
  bool heater_allowed;       ///< Нагреватель разрешён (ложь при защёлке или отказе датчика).
  bool watering_allowed;     ///< Автополив разрешён (насос и достоверное время).
  bool loads_safe_required;  ///< Нагрузки должны быть в безопасном состоянии.
  bool alarm_started;        ///< Фронт: защёлка сработала на этом проходе.
  bool overflow_started;     ///< Фронт: перелив начался.
  bool overflow_ended;       ///< Фронт: перелив закончился.
};

/// @brief Правила защиты установки (план §3.9, §P5).
///
/// @details Чистая логика: не читает пины и не управляет реле. Значения
/// приходят в SafetyInput, решение читается из verdict().
///
/// Защёлка низкого уровня не снимается ничем, кроме перезапуска контроллера:
/// у класса нет метода сброса, поэтому снять её из веба или сервисного режима
/// невозможно по построению.
class SafetyLogic {
public:
  SafetyLogic() noexcept;

  /// @brief Пересчитать решение по текущим входам.
  void update(const SafetyInput& input) noexcept;

  /// @brief Текущее решение.
  [[nodiscard]] const SafetyVerdict& verdict() const noexcept { return _verdict; }

  /// @brief Защёлкнута ли авария низкого уровня.
  [[nodiscard]] bool isLatched() const noexcept { return _verdict.low_level_latched; }

private:
  SafetyVerdict _verdict;
  bool _latched;
};

/// @brief Сработал ли поплавок при заданной полярности.
/// @param level_high Электрический уровень на входе.
/// @param active_high true — срабатывание соответствует высокому уровню.
[[nodiscard]] bool isFloatActive(bool level_high, bool active_high) noexcept;

/// @brief Сработал ли поплавок по чтению, с учётом достоверности.
/// @return true, если поплавок сработал или данных нет (fail-safe).
[[nodiscard]] bool isFloatTriggered(FloatReading reading) noexcept;

/// @brief Ограничить требуемое состояние нагрузок правилами безопасности.
///
/// @details Единственная точка, где запреты превращаются в команды нагрузкам.
/// Перелив намеренно не влияет на нагрузки: это только информационное событие
/// (решение заказчика от 2026-11-20).
///
/// @param requested Запрошенное логикой состояние.
/// @param verdict Текущее решение правил безопасности.
[[nodiscard]] relays::LoadDemand clampDemand(const relays::LoadDemand& requested,
                                             const SafetyVerdict& verdict) noexcept;

}  // namespace safety
}  // namespace hydro