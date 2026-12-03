#include "hydro/web/wifi_mailbox.hpp"

#include "test_framework.h"

namespace {

hydro::web::WifiSettingsForm form() {
  hydro::web::WifiSettingsForm value{};
  value.ssids[0][0] = 'A';
  value.ap_password[0] = 'B';
  return value;
}

}  // namespace

HYDRO_TEST(WifiMailbox, SubmitThenTake_preservesFormAndSequence) {
  hydro::web::WifiSettingsMailbox mailbox;
  uint32_t sequence = 0;
  HYDRO_CHECK(mailbox.submit(form(), sequence));
  hydro::web::WifiSettingsForm taken{};
  uint32_t taken_sequence = 0;
  HYDRO_CHECK(mailbox.take(taken, taken_sequence));
  HYDRO_CHECK_EQ(sequence, 1);
  HYDRO_CHECK_EQ(taken_sequence, 1);
  HYDRO_CHECK_EQ(taken.ssids[0][0], 'A');
}

HYDRO_TEST(WifiMailbox, SecondSubmitBeforeTake_isRejected) {
  hydro::web::WifiSettingsMailbox mailbox;
  uint32_t first = 0;
  uint32_t second = 0;
  HYDRO_CHECK(mailbox.submit(form(), first));
  HYDRO_CHECK(!mailbox.submit(form(), second));
  HYDRO_CHECK_EQ(second, 0);
}

HYDRO_TEST(WifiMailbox, Result_isReturnedOnlyForOwnSequence) {
  hydro::web::WifiSettingsMailbox mailbox;
  uint32_t sequence = 0;
  HYDRO_CHECK(mailbox.submit(form(), sequence));
  mailbox.publishResult(
      {sequence, hydro::web::WifiApplyStatus::kApplied, hydro::net::WifiValidationError::kNone});
  hydro::web::WifiResult result{};
  HYDRO_CHECK(!mailbox.takeResult(sequence + 1U, result));
  HYDRO_CHECK(mailbox.takeResult(sequence, result));
  HYDRO_CHECK_EQ(static_cast<int>(result.status),
                 static_cast<int>(hydro::web::WifiApplyStatus::kApplied));
}