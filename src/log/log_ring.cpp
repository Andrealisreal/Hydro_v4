#include "hydro/log/log_ring.hpp"

namespace hydro {
namespace log {

bool LogRing::push(const LogRecord& record) noexcept {
  _records[_head] = record;
  _head = static_cast<uint8_t>((_head + 1U) % kRingCapacity);
  ++_accepted;

  if (_count < kRingCapacity) {
    ++_count;
    return false;
  }

  // Кольцо заполнено: новая запись вытеснила самую старую. Счётчик нужен,
  // чтобы переполнение было видно, а не терялось молча.
  ++_overwritten;
  return true;
}

uint8_t LogRing::size() const noexcept {
  return _count;
}

uint8_t LogRing::capacity() const noexcept {
  return kRingCapacity;
}

LogRecord LogRing::at(uint8_t index) const noexcept {
  if (index >= _count) {
    return LogRecord{0, 0, 0};
  }
  // Старейшая запись лежит на `_count` позиций позади `_head`.
  const uint8_t oldest = static_cast<uint8_t>((_head + kRingCapacity - _count) % kRingCapacity);
  const uint8_t slot = static_cast<uint8_t>((oldest + index) % kRingCapacity);
  return _records[slot];
}

LogRecord LogRing::latest() const noexcept {
  if (_count == 0) {
    return LogRecord{0, 0, 0};
  }
  const uint8_t last = static_cast<uint8_t>((_head + kRingCapacity - 1U) % kRingCapacity);
  return _records[last];
}

uint32_t LogRing::acceptedTotal() const noexcept {
  return _accepted;
}

uint32_t LogRing::overwrittenTotal() const noexcept {
  return _overwritten;
}

void LogRing::clear() noexcept {
  _head = 0;
  _count = 0;
}

}  // namespace log
}  // namespace hydro