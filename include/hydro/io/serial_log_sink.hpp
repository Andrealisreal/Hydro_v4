#pragma once

#include "hydro/log/log_sink.hpp"

namespace hydro {
namespace io {

/// @brief Приёмник журнала в Serial.
///
/// @details Отдельный адаптер, а не прямая запись в `Serial` из ядра журнала:
/// ядро остаётся чистым и собирается в host-тестах без Arduino.
class SerialLogSink : public log::LogSink {
public:
  /// @brief Записать строку журнала в Serial.
  void write(const char* line, uint16_t length) override;
};

}  // namespace io
}  // namespace hydro