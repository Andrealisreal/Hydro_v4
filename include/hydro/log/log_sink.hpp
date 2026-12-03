#pragma once

#include <cstdint>

#include "hydro/log/log_codes.hpp"
#include "hydro/log/log_record.hpp"

namespace hydro {
namespace log {

/// @brief Приёмник журнала: строка для человека или сама запись для файла.
///
/// @details Реализации: Serial и Telnet принимают текст, файловый приёмник —
/// компактную запись. Журнал не знает, куда пишет, поэтому ядро журнала
/// остаётся чистым и тестируется на host без Arduino.
class LogSink {
public:
  virtual ~LogSink() {}

  /// @brief Принимает одну строку журнала целиком.
  /// @param line Текст с завершающим `\n`.
  /// @param length Длина без завершающего нуля.
  virtual void write(const char* line, uint16_t length) = 0;

  /// @brief Принимает саму запись, без текста.
  ///
  /// @details Нужен файловому приёмнику: в файл пишутся компактные записи по
  /// 8 байт, а текст собирается при чтении. Приёмникам, которым нужен только
  /// текст, переопределять метод не обязательно.
  virtual void writeRecord(const LogRecord& record) { (void)record; }
};

}  // namespace log
}  // namespace hydro