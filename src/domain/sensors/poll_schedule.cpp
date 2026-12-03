#include "hydro/sensors/poll_schedule.hpp"

namespace hydro {
namespace sensors {

PollSchedule::PollSchedule(uint32_t period_ms) noexcept
    : _period_ms(period_ms), _last_poll_ms(0), _polled(false) {}

bool PollSchedule::isDue(uint32_t now_ms) const noexcept {
  if (_period_ms == 0) {
    return true;
  }
  if (!_polled) {
    return true;
  }
  return static_cast<uint32_t>(now_ms - _last_poll_ms) >= _period_ms;
}

void PollSchedule::markPolled(uint32_t now_ms) noexcept {
  _last_poll_ms = now_ms;
  _polled = true;
}

uint32_t PollSchedule::remainingMs(uint32_t now_ms) const noexcept {
  if (_period_ms == 0) {
    return 0;
  }
  if (!_polled) {
    return 0;
  }
  const uint32_t elapsed = static_cast<uint32_t>(now_ms - _last_poll_ms);
  if (elapsed >= _period_ms) {
    return 0;
  }
  return _period_ms - elapsed;
}

}  // namespace sensors
}  // namespace hydro