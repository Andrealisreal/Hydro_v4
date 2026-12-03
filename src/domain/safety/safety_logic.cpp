#include "hydro/safety/safety_logic.hpp"

namespace hydro {
namespace safety {

SafetyLogic::SafetyLogic() noexcept : _verdict(), _latched(false) {
  _verdict.low_level_latched = false;
  _verdict.overflow = false;
  _verdict.pump_allowed = true;
  _verdict.heater_allowed = true;
  _verdict.watering_allowed = true;
  _verdict.loads_safe_required = false;
  _verdict.alarm_started = false;
  _verdict.overflow_started = false;
  _verdict.overflow_ended = false;
}

void SafetyLogic::update(const SafetyInput& input) noexcept {
  // Защёлка: срабатывает по активному или недостоверному поплавку минимума и
  // остаётся до перезапуска. Ветки снятия нет намеренно.
  if (!_latched && isFloatTriggered(input.level_min)) {
    _latched = true;
    _verdict.alarm_started = true;
  } else {
    _verdict.alarm_started = false;
  }
  _verdict.low_level_latched = _latched;

  // Перелив — информационное событие. Он не влияет ни на разрешения, ни на
  // нагрузки: заказчик отслеживает его лично.
  const bool overflow_now = isFloatTriggered(input.level_max);
  _verdict.overflow_started = overflow_now && !_verdict.overflow;
  _verdict.overflow_ended = !overflow_now && _verdict.overflow;
  _verdict.overflow = overflow_now;

  _verdict.pump_allowed = !_latched;
  _verdict.heater_allowed = !_latched && input.temperature_valid;
  _verdict.watering_allowed = _verdict.pump_allowed && input.time_valid;
  _verdict.loads_safe_required = input.critical_i2c_failure;
}

bool isFloatActive(bool level_high, bool active_high) noexcept {
  return level_high == active_high;
}

bool isFloatTriggered(FloatReading reading) noexcept {
  return reading != FloatReading::kInactive;
}

relays::LoadDemand clampDemand(const relays::LoadDemand& requested,
                               const SafetyVerdict& verdict) noexcept {
  if (verdict.loads_safe_required) {
    return relays::safeDemand();
  }

  relays::LoadDemand result = requested;
  if (!verdict.pump_allowed) {
    result.pump_pwm = 0;
  }
  if (!verdict.heater_allowed) {
    result.heater = relays::LoadState::kOff;
  }
  return result;
}

}  // namespace safety
}  // namespace hydro
