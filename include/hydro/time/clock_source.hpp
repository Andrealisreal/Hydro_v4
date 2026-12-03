#pragma once

#include "hydro/time/date_time.hpp"

namespace hydro {
namespace time {

/// @brief Источник времени с автономным ходом (RTC).
///
/// @details Чистая логика (TimeManager) работает только через этот интерфейс,
/// поэтому проверяется host-тестами с подставными часами.
class ClockSource {
public:
  virtual ~ClockSource() {}

  /// @brief Прочитать текущее время.
  /// @param out Момент времени; при ошибке не изменяется.
  /// @return true, если чтение удалось; значение ещё нужно проверить isValid().
  virtual bool read(DateTime& out) = 0;

  /// @brief Записать время в источник.
  /// @param value Новый момент времени.
  /// @return true при успешной записи.
  virtual bool write(const DateTime& value) = 0;
};

}  // namespace time
}  // namespace hydro