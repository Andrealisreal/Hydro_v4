#include "hydro/io/serial_log_sink.hpp"

#include <Arduino.h>

namespace hydro {
namespace io {

void SerialLogSink::write(const char* line, uint16_t length) {
  if (line == nullptr || length == 0) {
    return;
  }
  // write() вместо printf(): строка уже собрана ядром журнала, повторное
  // форматирование только съедало бы время в цикле управления.
  Serial.write(reinterpret_cast<const uint8_t*>(line), length);
}

}  // namespace io
}  // namespace hydro