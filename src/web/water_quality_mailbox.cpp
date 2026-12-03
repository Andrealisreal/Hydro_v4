#include "hydro/web/water_quality_mailbox.hpp"

namespace hydro {
namespace web {

void WaterQualityMailbox::lock() const noexcept {
  while (_busy.exchange(true, std::memory_order_acquire)) {
  }
}

void WaterQualityMailbox::unlock() const noexcept {
  _busy.store(false, std::memory_order_release);
}

bool WaterQualityMailbox::submit(const WaterQualityCalibrationCommand& command,
                                 uint32_t& sequence) noexcept {
  lock();
  if (_has_request) {
    unlock();
    return false;
  }
  _request = command;
  _request_sequence = _next_sequence;
  ++_next_sequence;
  if (_next_sequence == 0) {
    _next_sequence = 1;
  }
  _has_request = true;
  sequence = _request_sequence;
  unlock();
  return true;
}

bool WaterQualityMailbox::take(WaterQualityCalibrationCommand& command,
                               uint32_t& sequence) noexcept {
  lock();
  if (!_has_request) {
    unlock();
    return false;
  }
  command = _request;
  sequence = _request_sequence;
  _has_request = false;
  unlock();
  return true;
}

void WaterQualityMailbox::publishResult(const WaterQualityCalibrationResult& result) noexcept {
  lock();
  _result = result;
  _has_result = true;
  unlock();
}

bool WaterQualityMailbox::takeResult(uint32_t sequence,
                                     WaterQualityCalibrationResult& result) noexcept {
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