#pragma once

#include <cstdint>

#include "hydro/relays/loads.hpp"
#include "hydro/time/daily_window.hpp"

namespace hydro {
namespace light {

/// @brief Состояние освещения по суточному окну (план §3.2).
///
/// @details Оба канала модуля 0x08 переключаются одновременно, поэтому
/// состояние одно. Окно может пересекать полночь; конец окна исключается.
///
/// @param schedule Окно «включено с … до …».
/// @param minute_of_day Минуты от полуночи.
/// @return Требуемое состояние нагрузки.
[[nodiscard]] relays::LoadState lightState(const time::DailyWindow& schedule,
                                           uint16_t minute_of_day) noexcept;

}  // namespace light
}  // namespace hydro