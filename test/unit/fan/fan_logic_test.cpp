#include "hydro/fan/fan_logic.hpp"

#include "test_framework.h"

namespace {

using hydro::fan::FanController;
using hydro::fan::FanParams;
using hydro::settings::FanMode;
using hydro::time::DailyWindow;

/// @brief Ночь 22:00–06:00.
DailyWindow nightWindow() {
  return DailyWindow{1320, 360};
}

/// @brief Периодический режим: день 60/180 с, ночь 60/1800 с.
FanParams periodicParams() {
  FanParams params;
  params.mode = FanMode::kPeriodic;
  params.day_on_s = 60;
  params.day_off_s = 180;
  params.night_on_s = 60;
  params.night_off_s = 1800;
  return params;
}

/// @brief Режим «выключены» держит вентиляторы обесточенными.
HYDRO_TEST(FanTests, modeOff_staysOff) {
  FanController fans;
  FanParams params = periodicParams();
  params.mode = FanMode::kOff;
  fans.configure(params, nightWindow());
  fans.update(0, 720, true);
  HYDRO_CHECK(!fans.isOn());
}

/// @brief Режим «постоянно» не зависит от времени.
HYDRO_TEST(FanTests, modeAlways_runsWithoutTime) {
  FanController fans;
  FanParams params = periodicParams();
  params.mode = FanMode::kAlways;
  fans.configure(params, nightWindow());
  fans.update(0, 720, false);
  HYDRO_CHECK(fans.isOn());
}

/// @brief Периодический режим начинается с включения.
HYDRO_TEST(FanTests, periodic_startsOn) {
  FanController fans;
  fans.configure(periodicParams(), nightWindow());
  fans.update(0, 720, true);  // день
  HYDRO_CHECK(fans.isOn());
}

/// @brief Днём пауза равна дневному интервалу.
HYDRO_TEST(FanTests, periodicDay_usesDayOffInterval) {
  FanController fans;
  fans.configure(periodicParams(), nightWindow());
  fans.update(0, 720, true);
  fans.update(60000, 720, true);
  HYDRO_CHECK(!fans.isOn());

  fans.update(60000 + 180000 - 1, 720, true);
  HYDRO_CHECK(!fans.isOn());
  fans.update(60000 + 180000, 720, true);
  HYDRO_CHECK(fans.isOn());
}

/// @brief Ночью пауза равна ночному интервалу.
HYDRO_TEST(FanTests, periodicNight_usesNightOffInterval) {
  FanController fans;
  fans.configure(periodicParams(), nightWindow());
  fans.update(0, 1380, true);  // 23:00
  fans.update(60000, 1380, true);
  HYDRO_CHECK(!fans.isOn());

  fans.update(60000 + 180000, 1380, true);  // дневной паузы мало
  HYDRO_CHECK(!fans.isOn());

  fans.update(60000 + 1800000, 1380, true);
  HYDRO_CHECK(fans.isOn());
}

/// @brief Переход день→ночь начинает фазу заново с включения.
HYDRO_TEST(FanTests, dayToNight_restartsPhase) {
  FanController fans;
  fans.configure(periodicParams(), nightWindow());
  fans.update(0, 720, true);
  fans.update(60000, 720, true);  // в паузе
  HYDRO_CHECK(!fans.isOn());

  fans.update(61000, 1320, true);  // наступила ночь
  HYDRO_CHECK(fans.isOn());
}

/// @brief Без достоверного времени периодический режим не работает.
HYDRO_TEST(FanTests, periodicWithoutTime_staysOff) {
  FanController fans;
  fans.configure(periodicParams(), nightWindow());
  fans.update(0, 720, false);
  HYDRO_CHECK(!fans.isOn());
}

/// @brief Нулевой рабочий интервал выключает вентиляторы.
HYDRO_TEST(FanTests, zeroOnInterval_staysOff) {
  FanController fans;
  FanParams params = periodicParams();
  params.day_on_s = 0;
  fans.configure(params, nightWindow());
  fans.update(0, 720, true);
  HYDRO_CHECK(!fans.isOn());
}

/// @brief Нулевая пауза превращает периодический режим в постоянный.
HYDRO_TEST(FanTests, zeroOffInterval_runsAlways) {
  FanController fans;
  FanParams params = periodicParams();
  params.day_off_s = 0;
  fans.configure(params, nightWindow());
  fans.update(0, 720, true);
  HYDRO_CHECK(fans.isOn());
  fans.update(1000000, 720, true);
  HYDRO_CHECK(fans.isOn());
}

/// @brief Таймеры фазы: работа и пауза, остаток не уходит в минус.
HYDRO_TEST(FanTests, timers_trackPhase) {
  FanController fans;
  fans.configure(periodicParams(), nightWindow());
  fans.update(0, 720, true);
  HYDRO_CHECK_EQ(fans.phaseDurationMs(), 60000u);
  HYDRO_CHECK_EQ(fans.phaseElapsedMs(0), 0u);
  HYDRO_CHECK_EQ(fans.phaseRemainingMs(0), 60000u);
  HYDRO_CHECK_EQ(fans.phaseElapsedMs(20000), 20000u);
  HYDRO_CHECK_EQ(fans.phaseRemainingMs(20000), 40000u);

  fans.update(60000, 720, true);  // переключение на паузу
  HYDRO_CHECK_EQ(fans.phaseElapsedMs(60000), 0u);
  HYDRO_CHECK_EQ(fans.phaseDurationMs(), 180000u);
  HYDRO_CHECK_EQ(fans.phaseRemainingMs(61000), 179000u);
  // Отставание цикла не даёт остатку уйти в минус.
  HYDRO_CHECK_EQ(fans.phaseRemainingMs(60000 + 500000), 0u);
  HYDRO_CHECK_EQ(fans.phaseElapsedMs(60000 + 500000), 180000u);
}

/// @brief В режиме «постоянно» фазы нет, интервалы не действуют.
HYDRO_TEST(FanTests, timers_alwaysModeHasNoPhase) {
  FanController fans;
  FanParams params = periodicParams();
  params.mode = FanMode::kAlways;
  fans.configure(params, nightWindow());
  fans.update(0, 720, true);
  HYDRO_CHECK(fans.isOn());
  HYDRO_CHECK_EQ(fans.phaseDurationMs(), 0u);
  HYDRO_CHECK_EQ(fans.phaseRemainingMs(1000), 0u);
}

/// @brief Действующие интервалы ночью отличаются от дневных.
HYDRO_TEST(FanTests, timers_activeIntervalsFollowDayNight) {
  FanController fans;
  fans.configure(periodicParams(), nightWindow());
  fans.update(0, 720, true);  // день
  HYDRO_CHECK_EQ(fans.activeOnSeconds(), 60);
  HYDRO_CHECK_EQ(fans.activeOffSeconds(), 180);
  fans.update(1000, 1380, true);  // 23:00, ночь
  HYDRO_CHECK_EQ(fans.activeOnSeconds(), 60);
  HYDRO_CHECK_EQ(fans.activeOffSeconds(), 1800);
}

}  // namespace