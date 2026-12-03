#include "hydro/web/wifi_mailbox.hpp"

namespace hydro {
namespace web {

void WifiSettingsMailbox::lock() const noexcept {
  while (_busy.exchange(true, std::memory_order_acquire)) {
  }
}

void WifiSettingsMailbox::unlock() const noexcept {
  _busy.store(false, std::memory_order_release);
}

bool WifiSettingsMailbox::submit(const WifiSettingsForm& form, uint32_t& sequence) noexcept {
  lock();
  if (_has_request) {
    unlock();
    return false;
  }
  _request = form;
  _request_sequence = _next_sequence++;
  if (_next_sequence == 0) {
    _next_sequence = 1;
  }
  _has_request = true;
  sequence = _request_sequence;
  unlock();
  return true;
}

bool WifiSettingsMailbox::take(WifiSettingsForm& form, uint32_t& sequence) noexcept {
  lock();
  if (!_has_request) {
    unlock();
    return false;
  }
  form = _request;
  sequence = _request_sequence;
  _has_request = false;
  unlock();
  return true;
}

void WifiSettingsMailbox::publishResult(const WifiResult& result) noexcept {
  lock();
  _result = result;
  _has_result = true;
  unlock();
}

bool WifiSettingsMailbox::takeResult(uint32_t sequence, WifiResult& result) noexcept {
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

}  // namespace web
}  // namespace hydro