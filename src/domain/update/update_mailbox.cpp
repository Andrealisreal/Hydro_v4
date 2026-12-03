#include "hydro/update/update_mailbox.hpp"

namespace hydro {
namespace update {

void UpdateMailbox::lock() const noexcept {
  while (_busy.exchange(true, std::memory_order_acquire)) {
  }
}

void UpdateMailbox::unlock() const noexcept {
  _busy.store(false, std::memory_order_release);
}

bool UpdateMailbox::submit(const UpdateCommand& command, uint32_t& sequence) noexcept {
  lock();
  if (_has_command) {
    unlock();
    return false;
  }
  _command = command;
  _command.sequence = _next_sequence;
  sequence = _command.sequence;
  ++_next_sequence;
  if (_next_sequence == 0) {
    _next_sequence = 1;
  }
  _has_command = true;
  unlock();
  return true;
}

bool UpdateMailbox::take(UpdateCommand& command) noexcept {
  lock();
  if (!_has_command) {
    unlock();
    return false;
  }
  command = _command;
  _has_command = false;
  unlock();
  return true;
}

void UpdateMailbox::publishResult(const UpdateResult& result) noexcept {
  lock();
  _result = result;
  _has_result = true;
  unlock();
}

bool UpdateMailbox::takeResult(uint32_t sequence, UpdateResult& result) noexcept {
  lock();
  if (!_has_result || _result.sequence != sequence) {
    unlock();
    return false;
  }
  result = _result;
  _has_result = false;
  unlock();
  return true;
}

}  // namespace update
}  // namespace hydro