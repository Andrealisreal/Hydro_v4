#include "hydro/web/mqtt_mailbox.hpp"

namespace hydro {
namespace web {

void MqttMailbox::lock() const noexcept {
  while (_busy.exchange(true, std::memory_order_acquire)) {
  }
}

void MqttMailbox::unlock() const noexcept {
  _busy.store(false, std::memory_order_release);
}

bool MqttMailbox::submit(const mqtt::MqttSettings& candidate, uint32_t& sequence) noexcept {
  lock();
  if (_has_request) {
    unlock();
    return false;
  }
  _request = candidate;
  _request_sequence = _next_sequence++;
  if (_next_sequence == 0) {
    _next_sequence = 1;
  }
  _has_request = true;
  sequence = _request_sequence;
  unlock();
  return true;
}

bool MqttMailbox::take(mqtt::MqttSettings& candidate, uint32_t& sequence) noexcept {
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

void MqttMailbox::publishResult(const MqttResult& result) noexcept {
  lock();
  _result = result;
  _has_result = true;
  unlock();
}

bool MqttMailbox::takeResult(uint32_t sequence, MqttResult& result) noexcept {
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