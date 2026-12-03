#pragma once

#include <cstdint>

namespace hydro {
namespace safety {

/// @brief Антидребезг одного входа поплавка.
///
/// @details Механический поплавок дребезжит при замыкании, а линия с подтяжкой
/// 1 кОм ловит помехи от реле. Одного выброса длиной в миллисекунды достаточно,
/// чтобы защёлка низкого уровня взвелась до перезагрузки контроллера: на плате
/// 2026-11-21 поплавок дал короткий импульс через 3,5 с после старта, и насос
/// остался заблокированным при полном баке.
///
/// Поэтому решение принимается по сигналу, который продержался `kStableMs`.
/// Задержка в полсекунды на аварийном входе безопасна: реальный низкий уровень
/// держится минуты, и насос за это время не успевает ничего натворить.
class FloatDebounce {
public:
  /// @brief Сколько сигнал должен продержаться, чтобы считаться устойчивым.
  static constexpr uint32_t kStableMs = 500;

  FloatDebounce() noexcept;

  /// @brief Начать заново с известного состояния, без задержки.
  /// @param state Устойчивое состояние, которое считается действующим.
  void reset(bool state) noexcept;

  /// @brief Учесть очередное чтение входа.
  /// @param raw_active Сработал ли поплавок по сырому уровню.
  /// @param now_ms Текущее значение millis().
  /// @return Устойчивое состояние после этого чтения.
  [[nodiscard]] bool feed(bool raw_active, uint32_t now_ms) noexcept;

  /// @brief Действующее устойчивое состояние.
  [[nodiscard]] bool stable() const noexcept { return _stable; }

  /// @brief Есть ли незавершённое изменение, ещё не подтверждённое временем.
  [[nodiscard]] bool isPending() const noexcept { return _pending; }

private:
  bool _stable;
  bool _candidate;
  bool _pending;
  uint32_t _since_ms;
};

}  // namespace safety
}  // namespace hydro
