#pragma once

#include <cstdint>

#include "hydro/log/log_record.hpp"

namespace hydro {
namespace log {

/// @brief Ёмкость RAM-кольца журнала по числу записей.
///
/// @details 64 записи по 12 байт — 768 байт статической памяти. Кольцо держит
/// последние события; долговременное хранение — файл в LittleFS (этап P12).
constexpr uint8_t kRingCapacity = 64;

/// @brief Кольцевой буфер записей журнала.
///
/// @details Фиксированный массив, без динамической памяти: журнал не должен
/// влиять на цикл управления ни выделением памяти, ни фрагментацией. При
/// переполнении затирается самая старая запись, а счётчик вытеснений
/// увеличивается — переполнение не остаётся незамеченным.
class LogRing {
public:
  /// @brief Добавляет запись, при необходимости вытесняя самую старую.
  /// @return `true`, если запись вытеснена; `false`, если место было.
  bool push(const LogRecord& record) noexcept;

  /// @brief Число записей в кольце.
  [[nodiscard]] uint8_t size() const noexcept;

  /// @brief Ёмкость кольца.
  [[nodiscard]] uint8_t capacity() const noexcept;

  /// @brief Запись по порядку от старой к новой.
  /// @param index 0 — самая старая запись.
  /// @return Копия записи; при выходе за диапазон — запись из нулей.
  [[nodiscard]] LogRecord at(uint8_t index) const noexcept;

  /// @brief Самая свежая запись.
  /// @return Копия записи; при пустом кольце — запись из нулей.
  [[nodiscard]] LogRecord latest() const noexcept;

  /// @brief Сколько всего записей принято с момента запуска.
  [[nodiscard]] uint32_t acceptedTotal() const noexcept;

  /// @brief Сколько записей вытеснено переполнением.
  [[nodiscard]] uint32_t overwrittenTotal() const noexcept;

  /// @brief Очищает кольцо. Счётчики вытеснений сохраняются: они про потери.
  void clear() noexcept;

private:
  LogRecord _records[kRingCapacity] = {};
  uint8_t _head = 0;          ///< Индекс следующей записи.
  uint8_t _count = 0;         ///< Число заполненных ячеек.
  uint32_t _accepted = 0;     ///< Всего принято.
  uint32_t _overwritten = 0;  ///< Всего вытеснено.
};

}  // namespace log
}  // namespace hydro