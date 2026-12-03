#include "hydro/sensors/temperature.hpp"
#include "test_framework.h"

namespace {

using hydro::sensors::kMaxRecoveryAttempts;
using hydro::sensors::LineState;
using hydro::sensors::recoveryWorthTrying;

HYDRO_TEST(TemperatureRecovery, heldLowAttempts_areAllowed) {
  HYDRO_CHECK(recoveryWorthTrying(LineState::kHeldLow, 0, 0));
}

HYDRO_TEST(TemperatureRecovery, pulledUpNeedsNoRecovery) {
  HYDRO_CHECK(!recoveryWorthTrying(LineState::kPulledUp, 0, 0));
}

HYDRO_TEST(TemperatureRecovery, uncertainNeedsNoRecovery) {
  HYDRO_CHECK(!recoveryWorthTrying(LineState::kUncertain, 0, 0));
}

HYDRO_TEST(TemperatureRecovery, foundDeviceNeedsNoRecovery) {
  HYDRO_CHECK(!recoveryWorthTrying(LineState::kHeldLow, 1, 0));
}

HYDRO_TEST(TemperatureRecovery, attemptsAreLimited) {
  HYDRO_CHECK(recoveryWorthTrying(LineState::kHeldLow, 0, kMaxRecoveryAttempts - 1));
  HYDRO_CHECK(!recoveryWorthTrying(LineState::kHeldLow, 0, kMaxRecoveryAttempts));
}

HYDRO_TEST(TemperatureRecovery, attemptLimit_isSmall) {
  // Больше трёх попыток бессмысленно: при замыкании провода они не помогут,
  // а цикл занимают каждые 5 секунд.
  HYDRO_CHECK(kMaxRecoveryAttempts <= 5);
  HYDRO_CHECK(kMaxRecoveryAttempts >= 1);
}

}  // namespace