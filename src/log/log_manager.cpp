#include "hydro/log/log_manager.hpp"

#include "hydro/log/log_record.hpp"

namespace hydro {
namespace log {

bool LogManager::addSink(LogSink* sink) noexcept {
  if (sink == nullptr || _sink_count >= kMaxSinks) {
    return false;
  }
  _sinks[_sink_count] = sink;
  ++_sink_count;
  return true;
}

bool LogManager::log(uint32_t now_ms, EventCode code, int16_t value) noexcept {
  const uint16_t raw_code = static_cast<uint16_t>(code);
  const int16_t stored_value = hasValue(code) ? value : static_cast<int16_t>(0);

  // Повтор того же события внутри окна — это не событие, а частота вызова.
  if (_has_last && _last_code == raw_code && _last_value == stored_value &&
      static_cast<uint32_t>(now_ms - _last_time_ms) < kRepeatSuppressMs) {
    ++_suppressed;
    return false;
  }

  LogRecord record{now_ms, raw_code, stored_value, _clock_seconds};
  _ring.push(record);

  _has_last = true;
  _last_code = raw_code;
  _last_value = stored_value;
  _last_time_ms = now_ms;

  const uint16_t length = formatRecord(record, _line, sizeof(_line));
  if (length > 0) {
    notify(_line, length);
  }
  // Запись целиком нужна файловому приёмнику: он хранит компактный формат.
  for (uint8_t i = 0; i < _sink_count; ++i) {
    _sinks[i]->writeRecord(record);
  }
  return true;
}

void LogManager::setClock(bool reliable, const time::DateTime& local) noexcept {
  const uint32_t stamp = reliable ? time::toEpochSeconds(local) : 0;
  // Нулевая отметка означает «время неизвестно», поэтому 2000-01-01 00:00:00
  // (epoch == 0) так же трактуется как отсутствие времени.
  _clock_seconds = stamp;
}

const LogRing& LogManager::ring() const noexcept {
  return _ring;
}

uint32_t LogManager::suppressedTotal() const noexcept {
  return _suppressed;
}

void LogManager::resetRepeatFilter() noexcept {
  _has_last = false;
  _last_code = 0;
  _last_value = 0;
  _last_time_ms = 0;
}

void LogManager::notify(const char* line, uint16_t length) noexcept {
  for (uint8_t i = 0; i < _sink_count; ++i) {
    _sinks[i]->write(line, length);
  }
}

}  // namespace log
}  // namespace hydro