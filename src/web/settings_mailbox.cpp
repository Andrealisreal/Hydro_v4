#include "hydro/web/settings_mailbox.hpp"

#include <cstring>

namespace hydro {
namespace web {

void SettingsMailbox::lock() const noexcept {
  while (_busy.exchange(true, std::memory_order_acquire)) {
  }
}

void SettingsMailbox::unlock() const noexcept {
  _busy.store(false, std::memory_order_release);
}

bool SettingsMailbox::submit(const settings::Settings& candidate, uint32_t& sequence) noexcept {
  lock();
  if (_has_request) {
    unlock();
    return false;
  }
  _request = candidate;
  _request_sequence = _next_sequence;
  ++_next_sequence;
  if (_next_sequence == 0) {
    _next_sequence = 1;  // Номер 0 зарезервирован как «нет заявки».
  }
  _has_request = true;
  sequence = _request_sequence;
  unlock();
  return true;
}

bool SettingsMailbox::take(settings::Settings& candidate, uint32_t& sequence) noexcept {
  lock();
  if (!_has_request) {
    unlock();
    return false;
  }
  candidate = _request;
  sequence = _request_sequence;
  _has_request = false;
  unlock();
  return true;
}

void SettingsMailbox::publishResult(const SettingsResult& result) noexcept {
  lock();
  _result = result;
  _has_result = true;
  unlock();
}

bool SettingsMailbox::takeResult(uint32_t sequence, SettingsResult& result) noexcept {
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

bool SettingsMailbox::hasRequest() const noexcept {
  lock();
  const bool value = _has_request;
  unlock();
  return value;
}

}  // namespace web
}  // namespace hydro