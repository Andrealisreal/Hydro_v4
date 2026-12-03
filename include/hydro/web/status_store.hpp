#pragma once

#include <atomic>
#include <cstdint>

#include "hydro/web/status_snapshot.hpp"

namespace hydro {
namespace web {

/// @brief Обмен снимком состояния между циклом управления и задачей веба.
///
/// @details Пишет только цикл управления (ядро 1), читает только задача
/// веб-сервера (ядро 0). Обмен идёт через короткую критическую секцию: снимок
/// целиком копируется в обе стороны, поэтому читатель никогда не увидит
/// половину старого и половину нового состояния (AGENTS.md §10.4).
///
/// Секция ограничена копированием структуры из простых типов (около сотни
/// байт), поэтому ожидание не влияет на цикл управления.
class StatusStore {
public:
  /// @brief Опубликовать новое состояние.
  /// @param snapshot Снимок, собранный циклом управления.
  void publish(const StatusSnapshot& snapshot) noexcept;

  /// @brief Получить последний опубликованный снимок.
  /// @return Копия состояния; до первой публикации — снимок из нулей.
  [[nodiscard]] StatusSnapshot copy() const noexcept;

  /// @brief Сколько раз публиковалось состояние.
  [[nodiscard]] uint32_t publishCount() const noexcept {
    return _published.load(std::memory_order_relaxed);
  }

private:
  void lock() const noexcept;
  void unlock() const noexcept;

  mutable std::atomic<bool> _busy{false};
  mutable StatusSnapshot _data{};
  std::atomic<uint32_t> _published{0};
};

}  // namespace web
}  // namespace hydro
