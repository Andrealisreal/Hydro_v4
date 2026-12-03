#pragma once

#include <cstdint>

namespace hydro {
namespace heater {

/// @brief Параметры нагрева (план §3.3).
struct HeaterParams {
  int16_t setpoint_c10;        ///< Уставка, десятые доли °C.
  uint16_t hysteresis_c10;     ///< Гистерезис, десятые доли °C.
  uint16_t min_pause_seconds;  ///< Минимальная пауза между включениями, с.
};

/// @brief Управление нагревателем по уставке, гистерезису и минимальной паузе.
///
/// @details Правила:
///
/// 1. Нагреватель включается, когда температура **ниже уставки**.
/// 2. Выключается, когда температура **выше уставки плюс гистерезис**.
/// 3. Между этими границами состояние сохраняется — иначе реле дребезжало бы на
///    значении, равном уставке.
/// 4. После выключения должно пройти `min_pause_seconds`, прежде чем нагреватель
///    снова включится (план §3.3.2).
/// 5. Недостоверная температура немедленно выключает нагреватель и запускает ту
///    же паузу: после кратковременного сбоя датчика не будет частых переключений.
class HeaterController {
public:
  HeaterController() noexcept;

  /// @brief Задать параметры.
  void configure(const HeaterParams& params) noexcept;

  /// @brief Продвинуть состояние.
  /// @param now_ms Текущее значение millis().
  /// @param temp_c10 Температура жидкости, десятые доли °C.
  /// @param temp_valid Температура достоверна.
  void update(uint32_t now_ms, int16_t temp_c10, bool temp_valid) noexcept;

  /// @brief Нагреватель должен быть включён.
  [[nodiscard]] bool isOn() const noexcept { return _on; }

  /// @brief Сколько раз нагреватель включался.
  [[nodiscard]] uint32_t onCount() const noexcept { return _on_count; }

  /// @brief Остаток минимальной паузы, мс; 0 — пауза не действует.
  [[nodiscard]] uint32_t pauseRemainingMs(uint32_t now_ms) const noexcept;

  /// @brief Сколько длится текущее включение, мс; 0 — нагреватель выключен.
  [[nodiscard]] uint32_t onElapsedMs(uint32_t now_ms) const noexcept;

  /// @brief Суммарное время работы с момента запуска контроллера, мс.
  [[nodiscard]] uint32_t onTotalMs() const noexcept { return _on_total_ms; }

  /// @brief Настроенная минимальная пауза, с.
  [[nodiscard]] uint16_t minPauseSeconds() const noexcept { return _params.min_pause_seconds; }

private:
  void turnOn(uint32_t now_ms) noexcept;
  void turnOff(uint32_t now_ms) noexcept;
  [[nodiscard]] bool pauseElapsed(uint32_t now_ms) const noexcept;

  HeaterParams _params;
  bool _on;
  bool _pause_active;
  uint32_t _last_off_ms;
  uint32_t _on_started_ms;
  uint32_t _on_total_ms;
  uint32_t _on_count;
};

}  // namespace heater
}  // namespace hydro