#include "hydro/web/service_mailbox.hpp"

namespace hydro {
namespace web {

void ServiceMailbox::lock() const noexcept {
  while (_busy.exchange(true, std::memory_order_acquire)) {
  }
}

void ServiceMailbox::unlock() const noexcept {
  _busy.store(false, std::memory_order_release);
}

bool ServiceMailbox::submit(ServiceAction action, service::ServiceChannel channel, bool on,
                            uint32_t& sequence) noexcept {
  lock();
  if (_count >= kCapacity) {
    unlock();
    return false;
  }
  const uint8_t slot = static_cast<uint8_t>((_head + _count) % kCapacity);
  _commands[slot].sequence = _next_sequence;
  _commands[slot].action = action;
  _commands[slot].channel = channel;
  _commands[slot].on = on;
  sequence = _next_sequence;

  ++_next_sequence;
  if (_next_sequence == 0) {
    _next_sequence = 1;  // Номер 0 зарезервирован как «нет команды».
  }
  ++_count;
  unlock();
  return true;
}

bool ServiceMailbox::take(ServiceCommand& command) noexcept {
  lock();
  if (_count == 0) {
    unlock();
    return false;
  }
  command = _commands[_head];
  _head = static_cast<uint8_t>((_head + 1) % kCapacity);
  --_count;
  unlock();
  return true;
}

void ServiceMailbox::publishResult(const ServiceResult& result) noexcept {
  lock();
  if (_result_count < kCapacity) {
    _results[_result_count] = result;
    ++_result_count;
  } else {
    // Переполнение результатов: старый выбрасывается, чтобы свежий не потерялся.
    for (uint8_t index = 1; index < kCapacity; ++index) {
      _results[index - 1] = _results[index];
    }
    _results[kCapacity - 1] = result;
  }
  unlock();
}

bool ServiceMailbox::takeResult(uint32_t sequence, ServiceResult& result) noexcept {
  lock();
  for (uint8_t index = 0; index < _result_count; ++index) {
    if (_results[index].sequence != sequence) {
      continue;
    }
    result = _results[index];
    for (uint8_t shift = static_cast<uint8_t>(index + 1); shift < _result_count; ++shift) {
      _results[shift - 1] = _results[shift];
    }
    --_result_count;
    unlock();
    return true;
  }
  unlock();
  return false;
}

uint8_t ServiceMailbox::pendingCount() const noexcept {
  lock();
  const uint8_t count = _count;
  unlock();
  return count;
}

}  // namespace web
}  // namespace hydro