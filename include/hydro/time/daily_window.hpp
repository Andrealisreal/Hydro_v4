#pragma once

#include <cstdint>

namespace hydro {
namespace time {

/// @brief Число минут в сутках.
constexpr uint16_t kMinutesPerDay = 1440;

/// @brief Суточное окно: начало и конец в минутах от полуночи.
///
/// @details Окно может пересекать полночь (например, 22:00–06:00). Конец
/// трактуется как исключающая граница: в 22:00 насос уже разрешён, в 06:00 —
/// ещё нет.
struct DailyWindow {
  uint16_t start_minute;  ///< Начало, 0…1439.
  uint16_t end_minute;    ///< Конец, 0…1439.
};

/// @brief Минуты от полуночи.
/// @param hour Часы, 0…23.
/// @param minute Минуты, 0…59.
[[nodiscard]] uint16_t minuteOfDay(uint8_t hour, uint8_t minute) noexcept;

/// @brief Окно задано в допустимых пределах.
[[nodiscard]] bool isWindowValid(const DailyWindow& window) noexcept;

/// @brief Окно пересекает полночь (конец раньше начала).
[[nodiscard]] bool crossesMidnight(const DailyWindow& window) noexcept;

/// @brief Момент попадает в окно.
/// @param window Окно.
/// @param minute_of_day Минуты от полуночи.
/// @return true, если момент внутри окна.
///
/// @details Начало включается, конец исключается. Если начало и конец совпадают,
/// окно считается круглосуточным.
[[nodiscard]] bool isInside(const DailyWindow& window, uint16_t minute_of_day) noexcept;

}  // namespace time
}  // namespace hydro