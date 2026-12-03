#include "hydro/log/log_record.hpp"

#include "hydro/time/date_time.hpp"

namespace hydro {
namespace log {
namespace {

class RecordWriter {
public:
  RecordWriter(char* out, uint16_t capacity) noexcept
      : _out(out), _capacity(capacity), _length(0), _ok(out != nullptr && capacity > 0) {
    if (_ok) {
      _out[0] = '\0';
    }
  }

  [[nodiscard]] bool ok() const noexcept { return _ok; }
  [[nodiscard]] uint16_t length() const noexcept { return _length; }

  void append(const char* text) noexcept {
    if (!_ok || text == nullptr) {
      _ok = false;
      return;
    }
    while (*text != '\0') {
      append(*text);
      if (!_ok) {
        return;
      }
      ++text;
    }
  }

  void append(char value) noexcept {
    if (!_ok || static_cast<uint32_t>(_length) + 1U >= _capacity) {
      _ok = false;
      return;
    }
    _out[_length] = value;
    ++_length;
    _out[_length] = '\0';
  }

  void appendUnsigned(uint32_t value) noexcept {
    uint32_t divisor = 1;
    while (value / divisor >= 10U && divisor <= 100000000U) {
      divisor *= 10U;
    }
    while (divisor > 0) {
      append(static_cast<char>('0' + ((value / divisor) % 10U)));
      if (!_ok) {
        return;
      }
      divisor /= 10U;
    }
  }

  void appendPadded(uint32_t value, uint8_t width) noexcept {
    uint32_t divisor = 1;
    for (uint8_t index = 1; index < width; ++index) {
      divisor *= 10U;
    }
    for (uint8_t index = 0; index < width; ++index) {
      append(static_cast<char>('0' + ((value / divisor) % 10U)));
      if (!_ok) {
        return;
      }
      divisor /= 10U;
    }
  }

  void appendSigned(int16_t value) noexcept {
    if (value < 0) {
      append('-');
      appendUnsigned(static_cast<uint32_t>(-(static_cast<int32_t>(value))));
    } else {
      appendUnsigned(static_cast<uint32_t>(value));
    }
  }

  void fail() noexcept {
    _ok = false;
    if (_out != nullptr && _capacity > 0) {
      _out[0] = '\0';
    }
  }

private:
  char* _out;
  uint16_t _capacity;
  uint16_t _length;
  bool _ok;
};

void appendDate(RecordWriter& writer, const time::DateTime& value) noexcept {
  writer.appendPadded(value.year, 4);
  writer.append('-');
  writer.appendPadded(value.month, 2);
  writer.append('-');
  writer.appendPadded(value.day, 2);
  writer.append(' ');
  writer.appendPadded(value.hour, 2);
  writer.append(':');
  writer.appendPadded(value.minute, 2);
  writer.append(':');
  writer.appendPadded(value.second, 2);
}

}  // namespace

uint16_t formatRecord(const LogRecord& record, char* out, uint16_t out_size) noexcept {
  RecordWriter writer(out, out_size);
  if (!writer.ok()) {
    return 0;
  }

  // Время записи: местное из самой записи плюс относительное от запуска. Первое
  // нужно человеку («когда это было»), второе — для интервалов внутри сеанса и
  // для записей, сделанных до синхронизации часов.
  time::DateTime moment{};
  if (record.local_seconds != 0 && time::fromEpochSeconds(record.local_seconds, moment)) {
    writer.append('[');
    appendDate(writer, moment);
  } else {
    writer.append("[---- -- -- --:--:--");
  }

  writer.append(" +");
  writer.appendUnsigned(record.time_ms);
  writer.append("ms] ");
  writer.append(eventName(static_cast<EventCode>(record.code)));
  if (hasValue(static_cast<EventCode>(record.code))) {
    writer.append(' ');
    writer.appendSigned(record.value);
  }
  writer.append('\n');
  if (!writer.ok()) {
    writer.fail();
    return 0;
  }
  return writer.length();
}

const char* resetReasonName(int16_t reason) noexcept {
  switch (reason) {
    case 1:
      return "power-on";
    case 2:
      return "external";
    case 3:
      return "software";
    case 4:
      return "panic";
    case 5:
      return "int-wdt";
    case 6:
      return "task-wdt";
    case 7:
      return "wdt";
    case 8:
      return "deepsleep";
    case 9:
      return "brownout";
    case 10:
      return "sdio";
    default:
      return "unknown";
  }
}

}  // namespace log
}  // namespace hydro