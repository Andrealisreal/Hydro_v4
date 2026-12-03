#include "hydro/sensors/poll_schedule.hpp"

#include "test_framework.h"

namespace {

using hydro::sensors::PollSchedule;

/// @brief Первый опрос выполняется сразу.
HYDRO_TEST(PollScheduleTests, firstCall_isDue) {
  const PollSchedule schedule(1000);
  HYDRO_CHECK(schedule.isDue(0));
  HYDRO_CHECK_EQ(schedule.remainingMs(0), 0);
}

/// @brief До истечения периода опрос не выполняется.
HYDRO_TEST(PollScheduleTests, beforePeriod_notDue) {
  PollSchedule schedule(1000);
  schedule.markPolled(0);
  HYDRO_CHECK(!schedule.isDue(999));
  HYDRO_CHECK_EQ(schedule.remainingMs(999), 1);
}

/// @brief Ровно на границе периода опрос выполняется.
HYDRO_TEST(PollScheduleTests, atPeriod_isDue) {
  PollSchedule schedule(1000);
  schedule.markPolled(0);
  HYDRO_CHECK(schedule.isDue(1000));
  HYDRO_CHECK_EQ(schedule.remainingMs(1000), 0);
}

/// @brief Переполнение millis() не ломает расписание.
HYDRO_TEST(PollScheduleTests, millisOverflow_stillCounts) {
  PollSchedule schedule(1000);
  const uint32_t near_wrap = 0xFFFFFF00u;  // за 256 мс до переполнения
  schedule.markPolled(near_wrap);

  // Прошло 512 мс (через ноль): периода в 1000 мс ещё нет.
  HYDRO_CHECK(!schedule.isDue(0x00000200u));

  // Прошло ровно 1000 мс (0x3E8) с момента опроса.
  HYDRO_CHECK(schedule.isDue(0x000002E8u));
}

/// @brief Нулевой период означает «опрашивать всегда».
HYDRO_TEST(PollScheduleTests, zeroPeriod_alwaysDue) {
  PollSchedule schedule(0);
  schedule.markPolled(100);
  HYDRO_CHECK(schedule.isDue(100));
  HYDRO_CHECK_EQ(schedule.remainingMs(100), 0);
}

}  // namespace