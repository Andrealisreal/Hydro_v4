#include "hydro/web/service_mailbox.hpp"

#include "test_framework.h"

namespace {

using hydro::service::DenyReason;
using hydro::service::ServiceChannel;
using hydro::web::ServiceAction;
using hydro::web::ServiceCommand;
using hydro::web::ServiceMailbox;
using hydro::web::ServiceResult;

}  // namespace

HYDRO_TEST(ServiceMailbox, Submit_thenTake_returnsCommand) {
  ServiceMailbox mailbox;
  uint32_t sequence = 0;
  HYDRO_CHECK(mailbox.submit(ServiceAction::kSetChannel, ServiceChannel::kPump, true, sequence));
  HYDRO_CHECK_EQ(sequence, 1);
  HYDRO_CHECK_EQ(mailbox.pendingCount(), 1);

  ServiceCommand command{};
  HYDRO_CHECK(mailbox.take(command));
  HYDRO_CHECK_EQ(command.sequence, 1);
  HYDRO_CHECK_EQ(static_cast<int>(command.action), static_cast<int>(ServiceAction::kSetChannel));
  HYDRO_CHECK_EQ(static_cast<int>(command.channel), static_cast<int>(ServiceChannel::kPump));
  HYDRO_CHECK(command.on);
  HYDRO_CHECK_EQ(mailbox.pendingCount(), 0);
}

HYDRO_TEST(ServiceMailbox, Take_whenEmpty_returnsFalse) {
  ServiceMailbox mailbox;
  ServiceCommand command{};
  HYDRO_CHECK(!mailbox.take(command));
}

HYDRO_TEST(ServiceMailbox, Submit_keepsOrder) {
  ServiceMailbox mailbox;
  uint32_t first = 0;
  uint32_t second = 0;
  HYDRO_CHECK(mailbox.submit(ServiceAction::kSetChannel, ServiceChannel::kFans, true, first));
  HYDRO_CHECK(mailbox.submit(ServiceAction::kAllOff, ServiceChannel::kFans, false, second));

  ServiceCommand command{};
  HYDRO_CHECK(mailbox.take(command));
  HYDRO_CHECK_EQ(static_cast<int>(command.action), static_cast<int>(ServiceAction::kSetChannel));
  HYDRO_CHECK(mailbox.take(command));
  HYDRO_CHECK_EQ(static_cast<int>(command.action), static_cast<int>(ServiceAction::kAllOff));
  HYDRO_CHECK(!mailbox.take(command));
}

HYDRO_TEST(ServiceMailbox, Submit_beyondCapacity_isRejected) {
  ServiceMailbox mailbox;
  uint32_t sequence = 0;
  for (uint8_t index = 0; index < ServiceMailbox::kCapacity; ++index) {
    HYDRO_CHECK(mailbox.submit(ServiceAction::kAllOff, ServiceChannel::kFans, false, sequence));
  }
  HYDRO_CHECK(!mailbox.submit(ServiceAction::kAllOff, ServiceChannel::kFans, false, sequence));
  HYDRO_CHECK_EQ(mailbox.pendingCount(), ServiceMailbox::kCapacity);
}

HYDRO_TEST(ServiceMailbox, TakeResult_matchesOwnSequence) {
  ServiceMailbox mailbox;
  uint32_t first = 0;
  uint32_t second = 0;
  HYDRO_CHECK(mailbox.submit(ServiceAction::kAllOff, ServiceChannel::kFans, false, first));
  HYDRO_CHECK(mailbox.submit(ServiceAction::kAllOff, ServiceChannel::kFans, false, second));

  mailbox.publishResult(ServiceResult{first, false, DenyReason::kLowLevelLatched});
  mailbox.publishResult(ServiceResult{second, true, DenyReason::kNone});

  ServiceResult result{};
  HYDRO_CHECK(mailbox.takeResult(second, result));
  HYDRO_CHECK(result.accepted);
  // Результат первого не потерялся, хотя его взяли вторым.
  HYDRO_CHECK(mailbox.takeResult(first, result));
  HYDRO_CHECK(!result.accepted);
  HYDRO_CHECK_EQ(static_cast<int>(result.reason), static_cast<int>(DenyReason::kLowLevelLatched));
}

HYDRO_TEST(ServiceMailbox, TakeResult_isOneShot) {
  ServiceMailbox mailbox;
  uint32_t sequence = 0;
  HYDRO_CHECK(mailbox.submit(ServiceAction::kExit, ServiceChannel::kFans, false, sequence));
  mailbox.publishResult(ServiceResult{sequence, true, DenyReason::kNone});

  ServiceResult result{};
  HYDRO_CHECK(mailbox.takeResult(sequence, result));
  HYDRO_CHECK(!mailbox.takeResult(sequence, result));
}

HYDRO_TEST(ServiceMailbox, TakeResult_foreignSequence_returnsFalse) {
  ServiceMailbox mailbox;
  uint32_t sequence = 0;
  HYDRO_CHECK(mailbox.submit(ServiceAction::kExit, ServiceChannel::kFans, false, sequence));
  mailbox.publishResult(ServiceResult{sequence, true, DenyReason::kNone});

  ServiceResult result{};
  HYDRO_CHECK(!mailbox.takeResult(sequence + 5, result));
}

HYDRO_TEST(ServiceMailbox, Sequences_areUniqueAndNonZero) {
  ServiceMailbox mailbox;
  uint32_t previous = 0;
  for (uint8_t index = 0; index < ServiceMailbox::kCapacity; ++index) {
    uint32_t sequence = 0;
    HYDRO_CHECK(mailbox.submit(ServiceAction::kAllOff, ServiceChannel::kFans, false, sequence));
    HYDRO_CHECK(sequence != 0);
    HYDRO_CHECK(sequence > previous);
    previous = sequence;
  }
}