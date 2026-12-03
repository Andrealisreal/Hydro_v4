#pragma once

#include <TroykaRTC.h>

#include "hydro/time/clock_source.hpp"

namespace hydro {
namespace io {

/// @brief Источник времени на DS1307 (модуль RTC, адрес 0x68).
///
/// @details Библиотека TroykaRTC не сообщает об ошибках шины, поэтому адаптер
/// сам проверяет, что модуль отвечает, и подтверждает запись чтением обратно.
/// Иначе отсутствие RTC выглядело бы как «достоверное» время из нулей.
class RtcClockSource final : public time::ClockSource {
public:
  /// @brief Создать источник.
  RtcClockSource() noexcept;

  /// @brief Инициализировать шину и проверить, что DS1307 отвечает.
  /// @return true, если модуль найден.
  bool begin();

  /// @brief Модуль отвечает на шине.
  [[nodiscard]] bool isPresent() const noexcept { return _present; }

  bool read(time::DateTime& out) override;
  bool write(const time::DateTime& value) override;

private:
  /// @brief Проверить присутствие DS1307 на шине.
  [[nodiscard]] static bool probe();

  RTC _rtc;
  bool _present;
};

}  // namespace io
}  // namespace hydro