#include "hydro/web/water_quality_mailbox.hpp"

#include "test_framework.h"

namespace {

using hydro::sensors::WaterQualityChannel;
using hydro::web::WaterQualityCalibrationCommand;
using hydro::web::WaterQualityCalibrationResult;
using hydro::web::WaterQualityCalibrationStatus;
using hydro::web::WaterQualityMailbox;

WaterQualityCalibrationCommand command() {
  return {WaterQualityChannel::kPh, 1, 4000};
}

HYDRO_TEST(WaterQualityMailbox, SubmitThenTake_preservesCommandAndSequence) {
  WaterQualityMailbox mailbox;
  uint32_t sequence = 0;
  HYDRO_CHECK(mailbox.submit(command(), sequence));

  WaterQualityCalibrationCommand taken{};
  uint32_t taken_sequence = 0;
  HYDRO_CHECK(mailbox.take(taken, taken_sequence));
  HYDRO_CHECK_EQ(taken_sequence, sequence);
  HYDRO_CHECK_EQ(static_cast<int>(taken.channel), static_cast<int>(WaterQualityChannel::kPh));
  HYDRO_CHECK_EQ(taken.value, 4000);
}

HYDRO_TEST(WaterQualityMailbox, SecondSubmitBeforeTake_isRejected) {
  WaterQualityMailbox mailbox;
  uint32_t first = 0;
  uint32_t second = 0;
  HYDRO_CHECK(mailbox.submit(command(), first));
  HYDRO_CHECK(!mailbox.submit(command(), second));
}

HYDRO_TEST(WaterQualityMailbox, Result_isReturnedOnlyForOwnSequence) {
  WaterQualityMailbox mailbox;
  uint32_t sequence = 0;
  HYDRO_CHECK(mailbox.submit(command(), sequence));
  WaterQualityCalibrationCommand taken{};
  uint32_t taken_sequence = 0;
  HYDRO_CHECK(mailbox.take(taken, taken_sequence));

  mailbox.publishResult({sequence, WaterQualityCalibrationStatus::kAccepted});
  WaterQualityCalibrationResult result{};
  HYDRO_CHECK(!mailbox.takeResult(sequence + 1, result));
  HYDRO_CHECK(mailbox.takeResult(sequence, result));
  HYDRO_CHECK_EQ(static_cast<int>(result.status),
                 static_cast<int>(WaterQualityCalibrationStatus::kAccepted));
}

}  // namespace