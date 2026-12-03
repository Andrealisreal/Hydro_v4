#pragma once

#include <cstdint>

namespace hydro {
namespace led {

/// @brief Что показывает светодиод (план §P11.4).
///
/// @details Порядок значений задаёт приоритет: авария низкого уровня важнее
/// отказа шины, отказ шины важнее потери связи, потеря связи важнее перелива.
enum class LedState : uint8_t {
  kNormal = 0,     ///< Норма: ровный свет.
  kLowLevelAlarm,  ///< Защёлка низкого уровня: частая вспышка (раз в 200 мс).
  kCriticalI2c,    ///< Потеря модуля нагрузок: двойная вспышка.
  kWifiLost,       ///< Нет связи с сетью: редкая вспышка (раз в 2 с).
  kOverflow,       ///< Перелив: три короткие вспышки (информационно).
};

/// @brief Выбрать состояние индикатора по текущей обстановке.
///
/// @details Светодиод работает без сети: входы — только состояние защиты и
/// признак связи, вычисленные в цикле управления (AGENTS.md §9.3.9).
[[nodiscard]] LedState selectState(bool low_level_latched, bool critical_i2c, bool wifi_connected,
                                   bool overflow) noexcept;

/// @brief Вычисление «горить ли светодиоду сейчас» по состоянию и времени.
///
/// @details Чистая логика без пинов: узор считается от `millis()`, поэтому
/// мигание не зависит от периода цикла и не накапливает дрейф. Смена состояния
/// перезапускает узор с начала — оператор видит смену сразу.
class StatusLed {
public:
  StatusLed() noexcept;

  /// @brief Определить состояние светодиода на текущем проходе.
  /// @param now_ms Текущее значение millis().
  /// @param state Текущее состояние установки.
  /// @return true — светодиод должен быть включён.
  bool update(uint32_t now_ms, LedState state) noexcept;

  /// @brief Текущее состояние.
  [[nodiscard]] LedState state() const noexcept { return _state; }

private:
  LedState _state;
  uint32_t _start_ms;
  bool _initialized;
};

}  // namespace led
}  // namespace hydro