#pragma once

#include <cstdint>

namespace hydro {
namespace sensors {

/// @brief Расписание периодического опроса без блокировки цикла.
///
/// @details Опрос не должен занимать цикл: датчики читаются по расписанию, а
/// между опросами управление продолжает работать (AGENTS.md §5.1).
/// Сравнение времени учитывает переполнение millis().
class PollSchedule {
public:
  /// @brief Создать расписание.
  /// @param period_ms Период опроса, мс. Ноль трактуется как «опрашивать всегда».
  explicit PollSchedule(uint32_t period_ms) noexcept;

  /// @brief Пора ли опрашивать.
  /// @param now_ms Текущее значение millis().
  /// @return true при первом обращении и далее после каждого периода.
  [[nodiscard]] bool isDue(uint32_t now_ms) const noexcept;

  /// @brief Отметить, что опрос выполнен.
  /// @param now_ms Текущее значение millis().
  void markPolled(uint32_t now_ms) noexcept;

  /// @brief Сколько осталось до следующего опроса.
  /// @param now_ms Текущее значение millis().
  /// @return Остаток в миллисекундах; 0, если опрос уже пора выполнять.
  [[nodiscard]] uint32_t remainingMs(uint32_t now_ms) const noexcept;

  /// @brief Период опроса, мс.
  [[nodiscard]] uint32_t periodMs() const noexcept { return _period_ms; }

private:
  uint32_t _period_ms;
  uint32_t _last_poll_ms;
  bool _polled;
};

}  // namespace sensors
}  // namespace hydro