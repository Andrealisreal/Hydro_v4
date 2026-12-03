#include "hydro/net/wifi_backoff.hpp"

#include "test_framework.h"

namespace {

using hydro::net::retryDelayMs;

HYDRO_TEST(WifiBackoff, firstAttempt_returnsFiveSeconds) {
  HYDRO_CHECK_EQ(retryDelayMs(1), 5000);
}

HYDRO_TEST(WifiBackoff, secondAttempt_returnsTenSeconds) {
  HYDRO_CHECK_EQ(retryDelayMs(2), 10000);
}

HYDRO_TEST(WifiBackoff, thirdAttempt_returnsTwentySeconds) {
  HYDRO_CHECK_EQ(retryDelayMs(3), 20000);
}

HYDRO_TEST(WifiBackoff, fourthAttempt_returnsThirtySeconds) {
  HYDRO_CHECK_EQ(retryDelayMs(4), 30000);
}

HYDRO_TEST(WifiBackoff, zeroAttempt_treatedAsFirstAttempt) {
  HYDRO_CHECK_EQ(retryDelayMs(0), 5000);
}

HYDRO_TEST(WifiBackoff, attemptsBeyondSchedule_cappedAtThirtySeconds) {
  HYDRO_CHECK_EQ(retryDelayMs(5), 30000);
  HYDRO_CHECK_EQ(retryDelayMs(100), 30000);
  HYDRO_CHECK_EQ(retryDelayMs(0xFFFFFFFFu), 30000);
}

HYDRO_TEST(WifiBackoff, delays_neverDecrease) {
  uint32_t previous = retryDelayMs(1);
  for (uint32_t attempt = 2; attempt <= 10; ++attempt) {
    const uint32_t current = retryDelayMs(attempt);
    HYDRO_CHECK(current >= previous);
    previous = current;
  }
}

}  // namespace