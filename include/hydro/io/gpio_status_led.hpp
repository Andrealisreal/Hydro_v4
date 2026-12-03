#pragma once

#include <cstdint>

namespace hydro {
namespace io {

/// @brief Светодиод индикации на GPIO26 (решение Б4).
///
/// @details Пин не strapping, не UART и не Flash; выбран под индикацию
/// (docs/design/pinout.md). Светодиод управляется только из цикла управления и
/// не зависит от сети: индикация обязана работать при потере Wi-Fi
/// (AGENTS.md §9.3.9).
class GpioStatusLed {
public:
  /// @brief Пин светодиода.
  static constexpr uint8_t kPin = 26;

  /// @brief Настроить пин как выход и погасить светодиод.
  void begin() noexcept;

  /// @brief Включить или выключить светодиод.
  ///
  /// @details Уровень пишется только при изменении: цикл вызывает set() на
  /// каждом проходе, а дёргать пин без нужды незачем.
  void set(bool on) noexcept;

  /// @brief Светодиод горит.
  [[nodiscard]] bool isOn() const noexcept { return _on; }

private:
  bool _on = false;
};

}  // namespace io
}  // namespace hydro