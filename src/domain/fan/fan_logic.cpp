#include "hydro/fan/fan_logic.hpp"

namespace hydro {
namespace fan {

FanController::FanController() noexcept
    : _params(),
      _night(),
      _on(false),
      _phase_active(false),
      _phase_started_ms(0),
      _active_on_s(0),
      _active_off_s(0) {
  _params.mode = settings::FanMode::kOff;
  _params.day_on_s = 0;
  _params.day_off_s = 0;
  _params.night_on_s = 0;
  _params.night_off_s = 0;
  _night.start_minute = 0;
  _night.end_minute = 0;
}

void FanController::configure(const FanParams& params, const time::DailyWindow& night) noexcept {
  _params = params;
  _night = night;
}

void FanController::restartPhase(uint32_t now_ms, bool on) noexcept {
  _on = on;
  _phase_active = true;
  _phase_started_ms = now_ms;
}

uint32_t FanController::phaseDurationMs() const noexcept {
  if (!_phase_active) {
    return 0;
  }
  const uint32_t seconds = _on ? _active_on_s : _active_off_s;
  return static_cast<uint32_t>(seconds) * 1000u;
}

uint32_t FanController::phaseElapsedMs(uint32_t now_ms) const noexcept {
  if (!_phase_active) {
    return 0;
  }
  const uint32_t elapsed = static_cast<uint32_t>(now_ms - _phase_started_ms);
  const uint32_t duration = phaseDurationMs();
  return elapsed >= duration ? duration : elapsed;
}

uint32_t FanController::phaseRemainingMs(uint32_t now_ms) const noexcept {
  const uint32_t duration = phaseDurationMs();
  const uint32_t elapsed = phaseElapsedMs(now_ms);
  return duration > elapsed ? duration - elapsed : 0;
}

void FanController::update(uint32_t now_ms, uint16_t minute_of_day, bool schedule_valid) noexcept {
  if (_params.mode == settings::FanMode::kOff) {
    _on = false;
    _phase_active = false;
    return;
  }
  if (_params.mode == settings::FanMode::kAlways) {
    _on = true;
    _phase_active = false;
    return;
  }

  // Периодический режим без достоверного времени не запускается: неизвестно,
  // день сейчас или ночь, а угадывать интервалы нельзя.
  if (!schedule_valid) {
    _on = false;
    _phase_active = false;
    return;
  }

  const bool night_now = time::isInside(_night, minute_of_day);
  const uint16_t on_s = night_now ? _params.night_on_s : _params.day_on_s;
  const uint16_t off_s = night_now ? _params.night_off_s : _params.day_off_s;

  // Нулевой рабочий интервал — вентиляторы выключены; нулевая пауза — работают
  // постоянно. Иначе периодический режим превратился бы в вечный простой или
  // в непрерывную работу с дребезгом.
  if (on_s == 0) {
    _on = false;
    _phase_active = false;
    return;
  }
  if (off_s == 0) {
    _on = true;
    _phase_active = false;
    return;
  }

  if (on_s != _active_on_s || off_s != _active_off_s) {
    _active_on_s = on_s;
    _active_off_s = off_s;
    restartPhase(now_ms, true);
    return;
  }

  const uint32_t elapsed = static_cast<uint32_t>(now_ms - _phase_started_ms);
  if (_on) {
    if (elapsed >= static_cast<uint32_t>(on_s) * 1000u) {
      restartPhase(now_ms, false);
    }
    return;
  }
  if (elapsed >= static_cast<uint32_t>(off_s) * 1000u) {
    restartPhase(now_ms, true);
  }
}

}  // namespace fan
}  // namespace hydro