#include "hydro/heater/heater_logic.hpp"

namespace hydro {
namespace heater {

HeaterController::HeaterController() noexcept
    : _params(),
      _on(false),
      _pause_active(false),
      _last_off_ms(0),
      _on_started_ms(0),
      _on_total_ms(0),
      _on_count(0) {
  _params.setpoint_c10 = 0;
  _params.hysteresis_c10 = 0;
  _params.min_pause_seconds = 0;
}

void HeaterController::configure(const HeaterParams& params) noexcept {
  _params = params;
}

bool HeaterController::pauseElapsed(uint32_t now_ms) const noexcept {
  if (!_pause_active) {
    return true;
  }
  const uint32_t required = static_cast<uint32_t>(_params.min_pause_seconds) * 1000u;
  return static_cast<uint32_t>(now_ms - _last_off_ms) >= required;
}

void HeaterController::turnOn(uint32_t now_ms) noexcept {
  _on = true;
  _on_started_ms = now_ms;
  ++_on_count;
  _pause_active = false;
}

void HeaterController::turnOff(uint32_t now_ms) noexcept {
  // Время работы копится только за фактически проработанный интервал: реле,
  // выключенное защитой или уставкой, не должно добавлять «нулевые» включения.
  if (_on) {
    _on_total_ms += static_cast<uint32_t>(now_ms - _on_started_ms);
  }
  _on = false;
  _pause_active = true;
  _last_off_ms = now_ms;
}

uint32_t HeaterController::pauseRemainingMs(uint32_t now_ms) const noexcept {
  if (!_pause_active) {
    return 0;
  }
  const uint32_t required = static_cast<uint32_t>(_params.min_pause_seconds) * 1000u;
  const uint32_t elapsed = static_cast<uint32_t>(now_ms - _last_off_ms);
  return elapsed >= required ? 0 : required - elapsed;
}

uint32_t HeaterController::onElapsedMs(uint32_t now_ms) const noexcept {
  return _on ? static_cast<uint32_t>(now_ms - _on_started_ms) : 0;
}

void HeaterController::update(uint32_t now_ms, int16_t temp_c10, bool temp_valid) noexcept {
  if (!temp_valid) {
    if (_on) {
      turnOff(now_ms);
    } else {
      // Отказ датчика тоже запускает паузу: возврат значения не должен сразу
      // включать нагреватель.
      _pause_active = true;
      _last_off_ms = now_ms;
    }
    return;
  }

  if (_on) {
    const int32_t upper =
        static_cast<int32_t>(_params.setpoint_c10) + static_cast<int32_t>(_params.hysteresis_c10);
    if (static_cast<int32_t>(temp_c10) > upper) {
      turnOff(now_ms);
    }
    return;
  }

  if (static_cast<int32_t>(temp_c10) < static_cast<int32_t>(_params.setpoint_c10) &&
      pauseElapsed(now_ms)) {
    turnOn(now_ms);
  }
}

}  // namespace heater
}  // namespace hydro