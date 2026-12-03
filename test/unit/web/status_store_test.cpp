#include "hydro/web/status_store.hpp"

#include <cstdio>

#include "test_framework.h"

namespace {

using hydro::web::StatusSnapshot;
using hydro::web::StatusStore;

/// @brief Снимок с заметными значениями: по ним видно, что скопировано всё.
StatusSnapshot makeSnapshot(int16_t temperature_c10) {
  StatusSnapshot snapshot{};
  snapshot.uptime_ms = 1234;
  snapshot.stage = 2;
  snapshot.temperature_c10 = temperature_c10;
  snapshot.alarm_low_level = true;
  snapshot.load_pump_pwm = 4095;
  std::snprintf(snapshot.firmware, sizeof(snapshot.firmware), "1.2.3");
  std::snprintf(snapshot.ip, sizeof(snapshot.ip), "192.168.1.173");
  return snapshot;
}

}  // namespace

HYDRO_TEST(StatusStore, Copy_beforePublish_returnsZeroedSnapshot) {
  StatusStore store;
  const StatusSnapshot snapshot = store.copy();
  HYDRO_CHECK_EQ(snapshot.uptime_ms, 0);
  HYDRO_CHECK_EQ(snapshot.load_pump_pwm, 0);
  HYDRO_CHECK(!snapshot.alarm_low_level);
  HYDRO_CHECK_STREQ(snapshot.firmware, "");
  HYDRO_CHECK_EQ(store.publishCount(), 0);
}

HYDRO_TEST(StatusStore, Publish_thenCopy_returnsSameValues) {
  StatusStore store;
  store.publish(makeSnapshot(234));

  const StatusSnapshot snapshot = store.copy();
  HYDRO_CHECK_EQ(snapshot.uptime_ms, 1234);
  HYDRO_CHECK_EQ(static_cast<int>(snapshot.stage), 2);
  HYDRO_CHECK_EQ(snapshot.temperature_c10, 234);
  HYDRO_CHECK_EQ(snapshot.load_pump_pwm, 4095);
  HYDRO_CHECK(snapshot.alarm_low_level);
  HYDRO_CHECK_STREQ(snapshot.firmware, "1.2.3");
  HYDRO_CHECK_STREQ(snapshot.ip, "192.168.1.173");
}

HYDRO_TEST(StatusStore, PublishTwice_keepsLatest) {
  StatusStore store;
  store.publish(makeSnapshot(234));
  store.publish(makeSnapshot(-55));

  const StatusSnapshot snapshot = store.copy();
  HYDRO_CHECK_EQ(snapshot.temperature_c10, -55);
  HYDRO_CHECK_EQ(store.publishCount(), 2);
}

HYDRO_TEST(StatusStore, Copy_doesNotChangePublishedState) {
  StatusStore store;
  store.publish(makeSnapshot(200));

  StatusSnapshot first = store.copy();
  first.temperature_c10 = -100;  // Правка копии не должна влиять на хранилище.
  const StatusSnapshot second = store.copy();
  HYDRO_CHECK_EQ(second.temperature_c10, 200);
}

HYDRO_TEST(StatusStore, PublishDefaultAfterFilled_clearsState) {
  StatusStore store;
  store.publish(makeSnapshot(234));
  store.publish(StatusSnapshot{});

  const StatusSnapshot snapshot = store.copy();
  HYDRO_CHECK_EQ(snapshot.temperature_c10, 0);
  HYDRO_CHECK(!snapshot.alarm_low_level);
  HYDRO_CHECK_STREQ(snapshot.firmware, "");
}

HYDRO_TEST(StatusStore, PublishManyTimes_keepsConsistentCopies) {
  StatusStore store;
  uint32_t seen = 0;
  for (uint32_t index = 0; index < 50; ++index) {
    store.publish(makeSnapshot(static_cast<int16_t>(index)));
    const StatusSnapshot snapshot = store.copy();
    HYDRO_CHECK_EQ(snapshot.temperature_c10, static_cast<int16_t>(index));
    HYDRO_CHECK_EQ(snapshot.uptime_ms, 1234);
    ++seen;
  }
  HYDRO_CHECK_EQ(seen, 50);
  HYDRO_CHECK_EQ(store.publishCount(), 50);
}

HYDRO_TEST(StatusStore, PublishCount_isIndependentOfCopies) {
  StatusStore store;
  store.publish(makeSnapshot(1));
  store.copy();
  store.copy();
  HYDRO_CHECK_EQ(store.publishCount(), 1);
}