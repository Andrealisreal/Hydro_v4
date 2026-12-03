#include "hydro/heater/heater_logic.hpp"

#include "test_framework.h"

namespace {

using hydro::heater::HeaterController;
using hydro::heater::HeaterParams;

/// @brief Параметры по умолчанию: уставка 20,0 °C, гистерезис 1,0 °C, пауза 300 с.
HeaterParams defaultParams() {
  HeaterParams params;
  params.setpoint_c10 = 200;
  params.hysteresis_c10 = 10;
  params.min_pause_seconds = 300;
  return params;
}

/// @brief Ниже уставки нагреватель включается.
HYDRO_TEST(HeaterTests, belowSetpoint_turnsOn) {
  HeaterController heater;
  heater.configure(defaultParams());
  heater.update(0, 190, true);
  HYDRO_CHECK(heater.isOn());
  HYDRO_CHECK_EQ(heater.onCount(), 1);
}

/// @brief Ровно на уставке нагреватель не включается: граница строгая.
HYDRO_TEST(HeaterTests, atSetpoint_doesNotTurnOn) {
  HeaterController heater;
  heater.configure(defaultParams());
  heater.update(0, 200, true);
  HYDRO_CHECK(!heater.isOn());
}

/// @brief Между уставкой и уставкой плюс гистерезис состояние сохраняется.
HYDRO_TEST(HeaterTests, insideHysteresis_keepsState) {
  HeaterController heater;
  heater.configure(defaultParams());
  heater.update(0, 190, true);
  HYDRO_CHECK(heater.isOn());

  heater.update(1000, 205, true);  // ещё не выше 21,0 °C
  HYDRO_CHECK(heater.isOn());
}

/// @brief Выше уставки плюс гистерезис нагреватель выключается.
HYDRO_TEST(HeaterTests, aboveHysteresis_turnsOff) {
  HeaterController heater;
  heater.configure(defaultParams());
  heater.update(0, 190, true);
  heater.update(1000, 211, true);
  HYDRO_CHECK(!heater.isOn());
}

/// @brief Ровно на верхней границе нагреватель ещё работает: граница строгая.
HYDRO_TEST(HeaterTests, atUpperBoundary_staysOn) {
  HeaterController heater;
  heater.configure(defaultParams());
  heater.update(0, 190, true);
  heater.update(1000, 210, true);
  HYDRO_CHECK(heater.isOn());
}

/// @brief Минимальная пауза не даёт включиться сразу после выключения.
HYDRO_TEST(HeaterTests, minPause_delaysRestart) {
  HeaterController heater;
  heater.configure(defaultParams());
  heater.update(0, 190, true);     // включён
  heater.update(1000, 211, true);  // выключен, пауза с 1000 мс

  heater.update(2000, 190, true);  // температура низкая, но пауза не прошла
  HYDRO_CHECK(!heater.isOn());

  heater.update(1000 + 300000, 190, true);
  HYDRO_CHECK(heater.isOn());
  HYDRO_CHECK_EQ(heater.onCount(), 2);
}

/// @brief Недостоверная температура немедленно выключает нагреватель.
HYDRO_TEST(HeaterTests, invalidTemperature_turnsOff) {
  HeaterController heater;
  heater.configure(defaultParams());
  heater.update(0, 190, true);
  heater.update(1000, 0, false);
  HYDRO_CHECK(!heater.isOn());
}

/// @brief После отказа датчика нагреватель не включается мгновенно.
HYDRO_TEST(HeaterTests, afterSensorRecovery_waitsPause) {
  HeaterController heater;
  heater.configure(defaultParams());
  heater.update(0, 190, true);
  heater.update(1000, 0, false);   // отказ, пауза с 1000 мс
  heater.update(2000, 190, true);  // датчик вернулся, температура низкая
  HYDRO_CHECK(!heater.isOn());

  heater.update(1000 + 300000, 190, true);
  HYDRO_CHECK(heater.isOn());
}

/// @brief Нулевая пауза позволяет включаться сразу.
HYDRO_TEST(HeaterTests, zeroPause_allowsImmediateRestart) {
  HeaterController heater;
  HeaterParams params = defaultParams();
  params.min_pause_seconds = 0;
  heater.configure(params);

  heater.update(0, 190, true);
  heater.update(1000, 211, true);
  heater.update(2000, 190, true);
  HYDRO_CHECK(heater.isOn());
}

/// @brief Таймер работы: растёт только пока нагреватель включён.
HYDRO_TEST(HeaterTests, timers_onElapsedGrowsWhileOn) {
  HeaterController heater;
  heater.configure(defaultParams());
  heater.update(0, 190, true);
  HYDRO_CHECK_EQ(heater.onElapsedMs(0), 0u);
  HYDRO_CHECK_EQ(heater.onElapsedMs(65000), 65000u);
  HYDRO_CHECK_EQ(heater.onTotalMs(), 0u);  // ещё ни разу не выключался
  HYDRO_CHECK_EQ(heater.onCount(), 1u);
}

/// @brief Остаток паузы уменьшается и не уходит в минус.
HYDRO_TEST(HeaterTests, timers_pauseCountsDown) {
  HeaterController heater;
  heater.configure(defaultParams());
  heater.update(0, 190, true);
  heater.update(10000, 211, true);  // выключен, пауза 300 с с 10 с
  HYDRO_CHECK_EQ(heater.pauseRemainingMs(10000), 300000u);
  HYDRO_CHECK_EQ(heater.pauseRemainingMs(10000 + 120000), 180000u);
  HYDRO_CHECK_EQ(heater.pauseRemainingMs(10000 + 300000), 0u);
  HYDRO_CHECK_EQ(heater.pauseRemainingMs(10000 + 900000), 0u);
}

/// @brief Время работы копится за каждое включение.
HYDRO_TEST(HeaterTests, timers_totalAccumulates) {
  HeaterController heater;
  heater.configure(defaultParams());
  heater.update(0, 190, true);                       // вкл с 0 мс
  heater.update(60000, 211, true);                   // выкл: 60 с
  heater.update(60000 + 300000, 190, true);          // пауза прошла, вкл снова
  heater.update(60000 + 300000 + 30000, 211, true);  // выкл: ещё 30 с

  HYDRO_CHECK_EQ(heater.onTotalMs(), 90000u);
  HYDRO_CHECK_EQ(heater.onCount(), 2u);
  HYDRO_CHECK_EQ(heater.onElapsedMs(60000 + 330000), 0u);
  HYDRO_CHECK_EQ(heater.minPauseSeconds(), 300);
}

}  // namespace