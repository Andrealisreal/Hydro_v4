#pragma once

#include <cstdint>

#include "hydro/settings/settings.hpp"
#include "hydro/time/daily_window.hpp"

namespace hydro {
namespace fan {

/// @brief Параметры вентиляторов.
///
/// @details Режим берётся из настроек напрямую (`settings::FanMode`), чтобы не
/// держать второй одинаковый перечислитель.
struct FanParams {
  settings::FanMode mode;  ///< Режим: выключены, постоянно, периодически.
  uint16_t day_on_s;       ///< День: включены, с.
  uint16_t day_off_s;      ///< День: пауза, с.
  uint16_t night_on_s;     ///< Ночь: включены, с.
  uint16_t night_off_s;    ///< Ночь: пауза, с.
};

/// @brief Управление вентиляторами: выключены, постоянно или периодически.
///
/// @details ШИМ не используется (план §3.4.3): только включение и выключение.
/// В периодическом режиме интервалы свои для дня и ночи, границы ночи берутся из
/// настроек. При переходе день↔ночь фаза начинается заново с включения, чтобы
/// вентиляторы не зависли в паузе на весь ночной интервал.
class FanController {
public:
  FanController() noexcept;

  /// @brief Задать параметры и ночное окно.
  void configure(const FanParams& params, const time::DailyWindow& night) noexcept;

  /// @brief Продвинуть состояние.
  /// @param now_ms Текущее значение millis().
  /// @param minute_of_day Минуты от полуночи.
  /// @param schedule_valid Время достоверно; без него периодический режим
  /// невозможен, а постоянный продолжает работать.
  void update(uint32_t now_ms, uint16_t minute_of_day, bool schedule_valid) noexcept;

  /// @brief Вентиляторы должны быть включены.
  [[nodiscard]] bool isOn() const noexcept { return _on; }

  /// @brief Режим работы из настроек.
  [[nodiscard]] settings::FanMode mode() const noexcept { return _params.mode; }

  /// @brief Длительность текущей фазы, мс; 0 — фазы нет (постоянно/выключены).
  [[nodiscard]] uint32_t phaseDurationMs() const noexcept;

  /// @brief Сколько текущая фаза уже длится, мс.
  [[nodiscard]] uint32_t phaseElapsedMs(uint32_t now_ms) const noexcept;

  /// @brief Остаток текущей фазы, мс.
  [[nodiscard]] uint32_t phaseRemainingMs(uint32_t now_ms) const noexcept;

  /// @brief Действующий рабочий интервал, с (день или ночь).
  [[nodiscard]] uint16_t activeOnSeconds() const noexcept { return _active_on_s; }

  /// @brief Действующий интервал паузы, с (день или ночь).
  [[nodiscard]] uint16_t activeOffSeconds() const noexcept { return _active_off_s; }

private:
  void restartPhase(uint32_t now_ms, bool on) noexcept;

  FanParams _params;
  time::DailyWindow _night;
  bool _on;
  bool _phase_active;  ///< Идёт периодическая фаза с известным концом.
  uint32_t _phase_started_ms;
  uint16_t _active_on_s;
  uint16_t _active_off_s;
};

}  // namespace fan
}  // namespace hydro