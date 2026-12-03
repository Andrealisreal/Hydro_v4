#include "hydro/web/settings_mailbox.hpp"

#include "test_framework.h"

namespace {

using hydro::settings::ApplyStatus;
using hydro::settings::FieldId;
using hydro::settings::Settings;
using hydro::web::SettingsMailbox;
using hydro::web::SettingsResult;

Settings candidateWithPause(uint16_t pause_s) {
  Settings settings = hydro::settings::kDefaults;
  settings.heater_min_pause_s = pause_s;
  return settings;
}

}  // namespace

HYDRO_TEST(SettingsMailbox, SubmitThenTake_returnsSameSet) {
  SettingsMailbox mailbox;
  uint32_t sequence = 0;
  HYDRO_CHECK(mailbox.submit(candidateWithPause(120), sequence));
  HYDRO_CHECK_EQ(sequence, 1);
  HYDRO_CHECK(mailbox.hasRequest());

  Settings taken{};
  uint32_t taken_sequence = 0;
  HYDRO_CHECK(mailbox.take(taken, taken_sequence));
  HYDRO_CHECK_EQ(taken_sequence, 1);
  HYDRO_CHECK_EQ(taken.heater_min_pause_s, 120);
  HYDRO_CHECK(!mailbox.hasRequest());
}

HYDRO_TEST(SettingsMailbox, Take_withoutSubmit_returnsFalse) {
  SettingsMailbox mailbox;
  Settings taken{};
  uint32_t sequence = 0;
  HYDRO_CHECK(!mailbox.take(taken, sequence));
  HYDRO_CHECK_EQ(sequence, 0);
}

HYDRO_TEST(SettingsMailbox, SecondSubmitBeforeTake_isRejected) {
  SettingsMailbox mailbox;
  uint32_t first = 0;
  uint32_t second = 0;
  HYDRO_CHECK(mailbox.submit(candidateWithPause(120), first));
  // Второй браузер не должен попасть в «полузапись».
  HYDRO_CHECK(!mailbox.submit(candidateWithPause(180), second));
  HYDRO_CHECK_EQ(second, 0);

  Settings taken{};
  uint32_t sequence = 0;
  HYDRO_CHECK(mailbox.take(taken, sequence));
  HYDRO_CHECK_EQ(taken.heater_min_pause_s, 120);
}

HYDRO_TEST(SettingsMailbox, SubmitAfterTake_getsNextSequence) {
  SettingsMailbox mailbox;
  uint32_t first = 0;
  uint32_t second = 0;
  HYDRO_CHECK(mailbox.submit(candidateWithPause(120), first));
  Settings taken{};
  uint32_t sequence = 0;
  HYDRO_CHECK(mailbox.take(taken, sequence));
  HYDRO_CHECK(mailbox.submit(candidateWithPause(240), second));
  HYDRO_CHECK_EQ(first, 1);
  HYDRO_CHECK_EQ(second, 2);
}

HYDRO_TEST(SettingsMailbox, TakeResult_forOwnSequence_returnsResult) {
  SettingsMailbox mailbox;
  uint32_t sequence = 0;
  HYDRO_CHECK(mailbox.submit(candidateWithPause(120), sequence));
  mailbox.publishResult(SettingsResult{sequence, ApplyStatus::kApplied, FieldId::kNone});

  SettingsResult result{};
  HYDRO_CHECK(mailbox.takeResult(sequence, result));
  HYDRO_CHECK_EQ(static_cast<int>(result.status), static_cast<int>(ApplyStatus::kApplied));
  HYDRO_CHECK_EQ(static_cast<int>(result.field), static_cast<int>(FieldId::kNone));
  // Результат одноразовый: второй раз его уже нет.
  HYDRO_CHECK(!mailbox.takeResult(sequence, result));
}

HYDRO_TEST(SettingsMailbox, TakeResult_forForeignKey_returnsFalse) {
  SettingsMailbox mailbox;
  uint32_t sequence = 0;
  HYDRO_CHECK(mailbox.submit(candidateWithPause(120), sequence));
  mailbox.publishResult(SettingsResult{sequence, ApplyStatus::kRejected, FieldId::kUtcOffset});

  SettingsResult result{};
  HYDRO_CHECK(!mailbox.takeResult(sequence + 1, result));
  // Свой результат при этом остаётся на месте.
  HYDRO_CHECK(mailbox.takeResult(sequence, result));
}

HYDRO_TEST(SettingsMailbox, TakeResult_withoutResult_returnsFalse) {
  SettingsMailbox mailbox;
  SettingsResult result{};
  HYDRO_CHECK(!mailbox.takeResult(1, result));
}

HYDRO_TEST(SettingsMailbox, TakeResult_keepsRejectedField) {
  SettingsMailbox mailbox;
  uint32_t sequence = 0;
  HYDRO_CHECK(mailbox.submit(candidateWithPause(120), sequence));
  mailbox.publishResult(SettingsResult{sequence, ApplyStatus::kRejected, FieldId::kNightWindow});

  SettingsResult result{};
  HYDRO_CHECK(mailbox.takeResult(sequence, result));
  HYDRO_CHECK_EQ(static_cast<int>(result.status), static_cast<int>(ApplyStatus::kRejected));
  HYDRO_CHECK_EQ(static_cast<int>(result.field), static_cast<int>(FieldId::kNightWindow));
}