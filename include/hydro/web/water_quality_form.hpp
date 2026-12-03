#pragma once

#include <cstddef>

#include "hydro/web/water_quality_mailbox.hpp"

namespace hydro {
namespace web {

/// @brief Разобрать тело формы калибровки.
///
/// @details Тело содержит `channel=ph|tds`, `stage=1|2` и `value`. Для pH
/// допускается до трёх знаков после точки, TDS задаётся целым ppm.
[[nodiscard]] bool parseWaterQualityCalibrationForm(const char* body, size_t length,
                                                    WaterQualityCalibrationCommand& out) noexcept;

/// @brief Сформировать текст ошибки формы.
void formatWaterQualityCalibrationError(const char* message, char* out, size_t capacity) noexcept;

}  // namespace web
}  // namespace hydro