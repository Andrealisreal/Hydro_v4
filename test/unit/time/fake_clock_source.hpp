#pragma once

#include "hydro/time/clock_source.hpp"

namespace hydro {
namespace test {

/// @brief Подставные часы для host-тестов.
///
/// @details Позволяют воспроизвести отсутствие RTC, отказ чтения и отказ
/// записи, а также посчитать обращения.
class FakeClock final : public time::ClockSource {
public:
  bool fail_read = false;                           ///< Имитация отказа чтения.
  bool fail_write = false;                          ///< Имитация отказа записи.
  time::DateTime value = {2026, 11, 20, 12, 0, 0};  ///< Хранимое время.
  int read_count = 0;                               ///< Число обращений на чтение.
  int write_count = 0;                              ///< Число обращений на запись.

  /// @brief Сколько ближайших чтений вернуть мусором (имитация сбоя шины).
  int glitch_reads = 0;

  /// @brief Значение, которым имитируется сбой шины.
  time::DateTime glitch_value = {2165, 165, 165, 45, 45, 10};

  bool read(time::DateTime& out) override {
    ++read_count;
    if (fail_read) {
      return false;
    }
    if (glitch_reads > 0) {
      --glitch_reads;
      out = glitch_value;
      return true;
    }
    out = value;
    return true;
  }

  bool write(const time::DateTime& new_value) override {
    ++write_count;
    if (fail_write) {
      return false;
    }
    value = new_value;
    return true;
  }
};

}  // namespace test
}  // namespace hydro