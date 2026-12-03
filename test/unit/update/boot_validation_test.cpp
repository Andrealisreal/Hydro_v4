#include "hydro/update/boot_validation.hpp"

#include <limits>

#include "test_framework.h"

namespace {

struct FakeBootValidationPort final : hydro::update::BootValidationPort {
  bool pending = true;
  bool mark_valid = true;
  bool rollback = true;
  int mark_valid_calls = 0;
  int rollback_calls = 0;

  bool pendingVerify() const noexcept override { return pending; }

  bool markValid() noexcept override {
    ++mark_valid_calls;
    return mark_valid;
  }

  bool rollbackAndReboot() noexcept override {
    ++rollback_calls;
    return rollback;
  }
};

hydro::update::BootValidationInput readyInput() {
  return {true,
          false,
          true,
          hydro::update::kBootValidationMinFreeHeapBytes,
          hydro::update::kBootValidationMinFreeHeapBytes,
          false,
          false};
}

}  // namespace

HYDRO_TEST(BootValidation, inactive_image_does_not_call_loader) {
  FakeBootValidationPort port;
  port.pending = false;
  hydro::update::BootValidation validation(port);

  HYDRO_CHECK(!validation.begin());
  HYDRO_CHECK_EQ(validation.state(), hydro::update::BootValidationState::kInactive);
  HYDRO_CHECK_EQ(validation.update(0, readyInput()), hydro::update::BootValidationAction::kNone);
  HYDRO_CHECK_EQ(port.mark_valid_calls, 0);
  HYDRO_CHECK_EQ(port.rollback_calls, 0);
}

HYDRO_TEST(BootValidation, starts_window_then_marks_image_valid_after_sixty_seconds) {
  FakeBootValidationPort port;
  hydro::update::BootValidation validation(port);
  const hydro::update::BootValidationInput input = readyInput();

  HYDRO_CHECK(validation.begin());
  HYDRO_CHECK_EQ(validation.update(1000, input), hydro::update::BootValidationAction::kStarted);
  HYDRO_CHECK_EQ(validation.update(1000 + hydro::update::kBootValidationWindowMs - 1, input),
                 hydro::update::BootValidationAction::kNone);
  HYDRO_CHECK_EQ(validation.update(1000 + hydro::update::kBootValidationWindowMs, input),
                 hydro::update::BootValidationAction::kValidated);
  HYDRO_CHECK_EQ(validation.state(), hydro::update::BootValidationState::kValidated);
  HYDRO_CHECK_EQ(validation.windowStartedAtMs(), 1000U);
  HYDRO_CHECK_EQ(port.mark_valid_calls, 1);
  HYDRO_CHECK_EQ(port.rollback_calls, 0);
  HYDRO_CHECK_EQ(validation.update(1000 + hydro::update::kBootValidationWindowMs + 1, input),
                 hydro::update::BootValidationAction::kNone);
}

HYDRO_TEST(BootValidation, validation_window_handles_millis_wraparound) {
  FakeBootValidationPort port;
  hydro::update::BootValidation validation(port);
  const uint32_t start = std::numeric_limits<uint32_t>::max() - 10U;

  HYDRO_CHECK(validation.begin());
  HYDRO_CHECK_EQ(validation.update(start, readyInput()),
                 hydro::update::BootValidationAction::kStarted);
  HYDRO_CHECK_EQ(
      validation.update(start + hydro::update::kBootValidationWindowMs - 1U, readyInput()),
      hydro::update::BootValidationAction::kNone);
  HYDRO_CHECK_EQ(validation.update(start + hydro::update::kBootValidationWindowMs, readyInput()),
                 hydro::update::BootValidationAction::kValidated);
}

HYDRO_TEST(BootValidation, no_network_does_not_block_validation) {
  FakeBootValidationPort port;
  hydro::update::BootValidation validation(port);
  hydro::update::BootValidationInput input = readyInput();
  input.network_available = false;
  input.web_task_started = false;

  HYDRO_CHECK(validation.begin());
  HYDRO_CHECK_EQ(validation.update(0, input), hydro::update::BootValidationAction::kStarted);
  HYDRO_CHECK_EQ(validation.update(hydro::update::kBootValidationWindowMs, input),
                 hydro::update::BootValidationAction::kValidated);
  HYDRO_CHECK_EQ(port.rollback_calls, 0);
}

HYDRO_TEST(BootValidation, connected_controller_requires_web_task_before_deadline) {
  FakeBootValidationPort port;
  hydro::update::BootValidation validation(port);
  hydro::update::BootValidationInput input = readyInput();
  input.network_available = true;
  input.web_task_started = false;

  HYDRO_CHECK(validation.begin());
  HYDRO_CHECK_EQ(validation.update(10, input), hydro::update::BootValidationAction::kStarted);
  HYDRO_CHECK_EQ(validation.update(10 + hydro::update::kBootValidationWindowMs, input),
                 hydro::update::BootValidationAction::kRollbackRequested);
  HYDRO_CHECK_EQ(validation.failure(), hydro::update::BootValidationFailure::kWebUnavailable);
  HYDRO_CHECK_EQ(port.rollback_calls, 1);
}

HYDRO_TEST(BootValidation, critical_inputs_request_immediate_rollback) {
  FakeBootValidationPort port;
  hydro::update::BootValidation validation(port);
  hydro::update::BootValidationInput input = readyInput();
  input.critical_i2c_failure = true;

  HYDRO_CHECK(validation.begin());
  HYDRO_CHECK_EQ(validation.update(0, input),
                 hydro::update::BootValidationAction::kRollbackRequested);
  HYDRO_CHECK_EQ(validation.failure(), hydro::update::BootValidationFailure::kCriticalI2c);
  HYDRO_CHECK_EQ(port.rollback_calls, 1);
}

HYDRO_TEST(BootValidation, uninitialized_safety_requests_immediate_rollback) {
  FakeBootValidationPort port;
  hydro::update::BootValidation validation(port);
  hydro::update::BootValidationInput input = readyInput();
  input.safety_initialized = false;

  HYDRO_CHECK(validation.begin());
  HYDRO_CHECK_EQ(validation.update(0, input),
                 hydro::update::BootValidationAction::kRollbackRequested);
  HYDRO_CHECK_EQ(validation.failure(), hydro::update::BootValidationFailure::kSafetyNotInitialized);
  HYDRO_CHECK_EQ(port.rollback_calls, 1);
}

HYDRO_TEST(BootValidation, unsafe_relays_during_window_request_rollback) {
  FakeBootValidationPort port;
  hydro::update::BootValidation validation(port);
  hydro::update::BootValidationInput input = readyInput();

  HYDRO_CHECK(validation.begin());
  HYDRO_CHECK_EQ(validation.update(0, input), hydro::update::BootValidationAction::kStarted);
  input.relays_safe = false;
  HYDRO_CHECK_EQ(validation.update(1, input),
                 hydro::update::BootValidationAction::kRollbackRequested);
  HYDRO_CHECK_EQ(validation.failure(), hydro::update::BootValidationFailure::kRelaysUnsafe);
  HYDRO_CHECK_EQ(port.rollback_calls, 1);
}

HYDRO_TEST(BootValidation, heap_threshold_is_inclusive_at_forty_eight_kib) {
  FakeBootValidationPort port;
  hydro::update::BootValidation validation(port);
  hydro::update::BootValidationInput input = readyInput();

  HYDRO_CHECK(validation.begin());
  HYDRO_CHECK_EQ(validation.update(0, input), hydro::update::BootValidationAction::kStarted);
  HYDRO_CHECK_EQ(validation.update(hydro::update::kBootValidationWindowMs, input),
                 hydro::update::BootValidationAction::kValidated);
  HYDRO_CHECK_EQ(port.rollback_calls, 0);
}

HYDRO_TEST(BootValidation, current_heap_below_threshold_requests_rollback) {
  FakeBootValidationPort port;
  hydro::update::BootValidation validation(port);
  hydro::update::BootValidationInput input = readyInput();
  input.heap_free = hydro::update::kBootValidationMinFreeHeapBytes - 1U;

  HYDRO_CHECK(validation.begin());
  HYDRO_CHECK_EQ(validation.update(0, input),
                 hydro::update::BootValidationAction::kRollbackRequested);
  HYDRO_CHECK_EQ(validation.failure(), hydro::update::BootValidationFailure::kCriticalMemory);
  HYDRO_CHECK_EQ(port.rollback_calls, 1);
}

HYDRO_TEST(BootValidation, minimum_heap_below_threshold_during_window_requests_rollback) {
  FakeBootValidationPort port;
  hydro::update::BootValidation validation(port);
  hydro::update::BootValidationInput input = readyInput();

  HYDRO_CHECK(validation.begin());
  HYDRO_CHECK_EQ(validation.update(0, input), hydro::update::BootValidationAction::kStarted);
  input.heap_min_free = hydro::update::kBootValidationMinFreeHeapBytes - 1U;
  HYDRO_CHECK_EQ(validation.update(1, input),
                 hydro::update::BootValidationAction::kRollbackRequested);
  HYDRO_CHECK_EQ(validation.failure(), hydro::update::BootValidationFailure::kCriticalMemory);
  HYDRO_CHECK_EQ(port.rollback_calls, 1);
}

HYDRO_TEST(BootValidation, failed_loader_operations_are_not_reported_as_valid) {
  FakeBootValidationPort port;
  port.mark_valid = false;
  port.rollback = false;
  hydro::update::BootValidation validation(port);

  HYDRO_CHECK(validation.begin());
  HYDRO_CHECK_EQ(validation.update(0, readyInput()), hydro::update::BootValidationAction::kStarted);
  HYDRO_CHECK_EQ(validation.update(hydro::update::kBootValidationWindowMs, readyInput()),
                 hydro::update::BootValidationAction::kFailed);
  HYDRO_CHECK_EQ(validation.state(), hydro::update::BootValidationState::kFailed);
  HYDRO_CHECK_EQ(validation.failure(), hydro::update::BootValidationFailure::kRollbackFailed);
  HYDRO_CHECK_EQ(port.mark_valid_calls, 1);
  HYDRO_CHECK_EQ(port.rollback_calls, 1);
}

HYDRO_TEST(BootValidation, failed_mark_valid_requests_rollback) {
  FakeBootValidationPort port;
  port.mark_valid = false;
  hydro::update::BootValidation validation(port);

  HYDRO_CHECK(validation.begin());
  HYDRO_CHECK_EQ(validation.update(0, readyInput()), hydro::update::BootValidationAction::kStarted);
  HYDRO_CHECK_EQ(validation.update(hydro::update::kBootValidationWindowMs, readyInput()),
                 hydro::update::BootValidationAction::kRollbackRequested);
  HYDRO_CHECK_EQ(validation.state(), hydro::update::BootValidationState::kRollbackRequested);
  HYDRO_CHECK_EQ(validation.failure(), hydro::update::BootValidationFailure::kMarkValidFailed);
  HYDRO_CHECK_EQ(port.mark_valid_calls, 1);
  HYDRO_CHECK_EQ(port.rollback_calls, 1);
}