#pragma once

#include <cstdint>

namespace hydro {
namespace net {

/// @brief Число шагов расписания повторных попыток подключения к Wi-Fi.
constexpr uint8_t kRetryScheduleSize = 4;

namespace detail {

/// @brief Расписание задержек повторного подключения, мс (AGENTS.md §10.1).
constexpr uint32_t kRetryDelaysMs[kRetryScheduleSize] = {5000, 10000, 20000, 30000};

}  // namespace detail

/// @brief Задержка перед очередной попыткой подключения к Wi-Fi.
///
/// @details Расписание по AGENTS.md §10.1: 5 / 10 / 20 / 30 с, потолок 30 с.
/// Значение 0 трактуется как первая попытка.
///
/// Функция чистая (без Arduino, ESP32 и FreeRTOS), поэтому объявлена
/// в заголовке и проверяется host-тестами в среде native.
///
/// @param attempt Номер попытки, начиная с 1.
/// @return Задержка в миллисекундах.
[[nodiscard]] inline uint32_t retryDelayMs(uint32_t attempt) noexcept {
  if (attempt == 0) {
    return detail::kRetryDelaysMs[0];
  }
  const uint32_t index = attempt - 1;
  if (index < static_cast<uint32_t>(kRetryScheduleSize)) {
    return detail::kRetryDelaysMs[index];
  }
  return detail::kRetryDelaysMs[kRetryScheduleSize - 1];
}

}  // namespace net
}  // namespace hydro
