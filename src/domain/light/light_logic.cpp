#include "hydro/light/light_logic.hpp"

namespace hydro {
namespace light {

relays::LoadState lightState(const time::DailyWindow& schedule, uint16_t minute_of_day) noexcept {
  return time::isInside(schedule, minute_of_day) ? relays::LoadState::kOn : relays::LoadState::kOff;
}

}  // namespace light
}  // namespace hydro