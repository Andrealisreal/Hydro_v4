#include "hydro/time/daily_window.hpp"

namespace hydro {
namespace time {

uint16_t minuteOfDay(uint8_t hour, uint8_t minute) noexcept {
  return static_cast<uint16_t>(static_cast<uint16_t>(hour) * 60u + minute);
}

bool isWindowValid(const DailyWindow& window) noexcept {
  return window.start_minute < kMinutesPerDay && window.end_minute < kMinutesPerDay;
}

bool crossesMidnight(const DailyWindow& window) noexcept {
  return window.end_minute < window.start_minute;
}

bool isInside(const DailyWindow& window, uint16_t minute_of_day) noexcept {
  if (minute_of_day >= kMinutesPerDay) {
    return false;
  }
  if (window.start_minute == window.end_minute) {
    // Совпадающие границы означают круглосуточное окно: иначе окно было бы
    // пустым, а для полива и света это привело бы к молчаливому отключению.
    return true;
  }
  if (crossesMidnight(window)) {
    return minute_of_day >= window.start_minute || minute_of_day < window.end_minute;
  }
  return minute_of_day >= window.start_minute && minute_of_day < window.end_minute;
}

}  // namespace time
}  // namespace hydro