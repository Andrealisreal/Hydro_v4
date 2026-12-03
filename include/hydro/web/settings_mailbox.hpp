#pragma once

#include <atomic>
#include <cstdint>

#include "hydro/settings/settings.hpp"
#include "hydro/settings/settings_manager.hpp"

namespace hydro {
namespace web {

/// @brief Результат применения заявки на настройки.
struct SettingsResult {
  uint32_t sequence;             ///< Номер заявки.
  settings::ApplyStatus status;  ///< Исход применения.
  settings::FieldId field;       ///< Поле, на котором набор отклонён.
};

/// @brief Одна заявка «веб → цикл управления» вместе с её результатом.
///
/// @details Веб не вызывает `SettingsManager` сам (AGENTS.md §10.4): он кладёт
/// заявку, цикл управления применяет её и публикует результат. Слот один: пока
/// предыдущая заявка не забрана, новая не принимается. Поэтому два браузера не
/// могут дать «полузаписи» — второй получит отказ и повторит позже
/// (критерий этапа P10).
///
/// Номер заявки нужен, чтобы веб дождался именно своего результата, а не
/// чужого: заявки и результаты ходят между двумя задачами на разных ядрах.
class SettingsMailbox {
public:
  /// @brief Положить заявку.
  /// @param candidate Предлагаемый набор настроек.
  /// @param sequence Номер заявки, присвоенный при приёме.
  /// @return false, если предыдущая заявка ещё не забрана.
  bool submit(const settings::Settings& candidate, uint32_t& sequence) noexcept;

  /// @brief Забрать заявку. Вызывается циклом управления.
  /// @param candidate Предлагаемый набор.
  /// @param sequence Номер заявки.
  /// @return false, если заявки нет.
  bool take(settings::Settings& candidate, uint32_t& sequence) noexcept;

  /// @brief Опубликовать результат применения.
  void publishResult(const SettingsResult& result) noexcept;

  /// @brief Забрать результат своей заявки.
  /// @param sequence Номер заявки, выданный `submit()`.
  /// @param result Результат; заполняется только при возврате true.
  /// @return false, если результата этой заявки ещё нет.
  bool takeResult(uint32_t sequence, SettingsResult& result) noexcept;

  /// @brief Есть ли непринятая заявка.
  [[nodiscard]] bool hasRequest() const noexcept;

private:
  void lock() const noexcept;
  void unlock() const noexcept;

  mutable std::atomic<bool> _busy{false};
  bool _has_request = false;
  settings::Settings _request{};
  uint32_t _request_sequence = 0;
  uint32_t _next_sequence = 1;
  bool _has_result = false;
  SettingsResult _result{};
};

}  // namespace web
}  // namespace hydro