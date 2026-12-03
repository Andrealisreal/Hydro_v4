#include "hydro/update/boot_validation.hpp"

namespace hydro {
namespace update {

BootValidation::BootValidation(BootValidationPort& port) noexcept
    : _port(port),
      _state(BootValidationState::kInactive),
      _failure(BootValidationFailure::kNone),
      _window_started_ms(0),
      _window_started(false) {}

bool BootValidation::begin() noexcept {
  if (!_port.pendingVerify()) {
    _state = BootValidationState::kInactive;
    return false;
  }
  _state = BootValidationState::kWaiting;
  _failure = BootValidationFailure::kNone;
  _window_started_ms = 0;
  _window_started = false;
  return true;
}

BootValidationAction BootValidation::rollback(BootValidationFailure failure) noexcept {
  _failure = failure;
  if (_port.rollbackAndReboot()) {
    _state = BootValidationState::kRollbackRequested;
    return BootValidationAction::kRollbackRequested;
  }
  _failure = BootValidationFailure::kRollbackFailed;
  _state = BootValidationState::kFailed;
  return BootValidationAction::kFailed;
}

BootValidationAction BootValidation::update(uint32_t now_ms,
                                            const BootValidationInput& input) noexcept {
  if (_state != BootValidationState::kWaiting) {
    return BootValidationAction::kNone;
  }

  if (!_window_started) {
    _window_started = true;
    _window_started_ms = now_ms;
    if (!input.safety_initialized) {
      return rollback(BootValidationFailure::kSafetyNotInitialized);
    }
    if (input.critical_i2c_failure) {
      return rollback(BootValidationFailure::kCriticalI2c);
    }
    if (!input.relays_safe) {
      return rollback(BootValidationFailure::kRelaysUnsafe);
    }
    if (input.heap_free < kBootValidationMinFreeHeapBytes ||
        input.heap_min_free < kBootValidationMinFreeHeapBytes) {
      return rollback(BootValidationFailure::kCriticalMemory);
    }
    return BootValidationAction::kStarted;
  }

  if (!input.safety_initialized) {
    return rollback(BootValidationFailure::kSafetyNotInitialized);
  }
  if (input.critical_i2c_failure) {
    return rollback(BootValidationFailure::kCriticalI2c);
  }
  if (!input.relays_safe) {
    return rollback(BootValidationFailure::kRelaysUnsafe);
  }
  if (input.heap_free < kBootValidationMinFreeHeapBytes ||
      input.heap_min_free < kBootValidationMinFreeHeapBytes) {
    return rollback(BootValidationFailure::kCriticalMemory);
  }

  if (static_cast<uint32_t>(now_ms - _window_started_ms) < kBootValidationWindowMs) {
    return BootValidationAction::kNone;
  }

  // A controller without Wi-Fi is still valid: automation and safety are local.
  if (input.network_available && !input.web_task_started) {
    return rollback(BootValidationFailure::kWebUnavailable);
  }
  if (!_port.markValid()) {
    return rollback(BootValidationFailure::kMarkValidFailed);
  }
  _state = BootValidationState::kValidated;
  return BootValidationAction::kValidated;
}

}  // namespace update
}  // namespace hydro