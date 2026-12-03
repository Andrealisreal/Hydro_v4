#include "hydro/safety/safety_logic.hpp"

#include "test_framework.h"

namespace {

using hydro::relays::LoadDemand;
using hydro::relays::LoadState;
using hydro::relays::safeDemand;
using hydro::safety::clampDemand;
using hydro::safety::FloatReading;
using hydro::safety::isFloatActive;
using hydro::safety::isFloatTriggered;
using hydro::safety::SafetyInput;
using hydro::safety::SafetyLogic;
using hydro::safety::SafetyVerdict;

/// @brief Все подсистемы в норме, поплавки не сработали.
SafetyInput normalInput() {
  SafetyInput input;
  input.level_min = FloatReading::kInactive;
  input.level_max = FloatReading::kInactive;
  input.temperature_valid = true;
  input.time_valid = true;
  input.critical_i2c_failure = false;
  return input;
}

/// @brief Набор, в котором всё разрешено.
LoadDemand fullDemand() {
  LoadDemand demand;
  demand.light = LoadState::kOn;
  demand.heater = LoadState::kOn;
  demand.compressor = LoadState::kOn;
  demand.fans = LoadState::kOn;
  demand.pump_pwm = 4095;
  return demand;
}

/// @brief В нормальном состоянии всё разрешено.
HYDRO_TEST(SafetyNormalTests, normalState_allowsEverything) {
  SafetyLogic logic;
  logic.update(normalInput());
  const SafetyVerdict& v = logic.verdict();

  HYDRO_CHECK(!v.low_level_latched);
  HYDRO_CHECK(!v.overflow);
  HYDRO_CHECK(v.pump_allowed);
  HYDRO_CHECK(v.heater_allowed);
  HYDRO_CHECK(v.watering_allowed);
  HYDRO_CHECK(!v.loads_safe_required);
  HYDRO_CHECK(!v.alarm_started);
}

/// @brief Срабатывание поплавка минимума защёлкивается до перезапуска.
HYDRO_TEST(SafetyLatchTests, lowLevel_latchesAndStaysLatched) {
  SafetyLogic logic;
  SafetyInput input = normalInput();
  input.level_min = FloatReading::kActive;
  logic.update(input);
  HYDRO_CHECK(logic.isLatched());
  HYDRO_CHECK(logic.verdict().alarm_started);
  HYDRO_CHECK(!logic.verdict().pump_allowed);
  HYDRO_CHECK(!logic.verdict().heater_allowed);

  // Поплавок вернулся в норму — защёлка не снимается.
  logic.update(normalInput());
  HYDRO_CHECK(logic.isLatched());
  HYDRO_CHECK(!logic.verdict().pump_allowed);
  HYDRO_CHECK(!logic.verdict().alarm_started);
}

/// @brief Недостоверный поплавок минимума трактуется как авария (fail-safe).
HYDRO_TEST(SafetyLatchTests, unreliableLowLevel_latchesAlarm) {
  SafetyLogic logic;
  SafetyInput input = normalInput();
  input.level_min = FloatReading::kUnreliable;
  logic.update(input);
  HYDRO_CHECK(logic.isLatched());
  HYDRO_CHECK(!logic.verdict().pump_allowed);
}

/// @brief Низкий уровень блокирует и автополив, даже при достоверном времени.
HYDRO_TEST(SafetyLatchTests, lowLevel_blocksWatering) {
  SafetyLogic logic;
  SafetyInput input = normalInput();
  input.level_min = FloatReading::kActive;
  logic.update(input);
  HYDRO_CHECK(!logic.verdict().watering_allowed);
}

/// @brief Перелив не влияет на разрешения: автоматика работает штатно.
HYDRO_TEST(SafetyOverflowTests, overflow_isInformationalOnly) {
  SafetyLogic logic;
  SafetyInput input = normalInput();
  input.level_max = FloatReading::kActive;
  logic.update(input);
  const SafetyVerdict& v = logic.verdict();

  HYDRO_CHECK(v.overflow);
  HYDRO_CHECK(!v.low_level_latched);
  HYDRO_CHECK(v.pump_allowed);
  HYDRO_CHECK(v.heater_allowed);
  HYDRO_CHECK(v.watering_allowed);
  HYDRO_CHECK(!v.loads_safe_required);
}

/// @brief Нагрузки при переливе не меняются.
HYDRO_TEST(SafetyOverflowTests, overflow_doesNotChangeDemand) {
  SafetyLogic logic;
  SafetyInput input = normalInput();
  input.level_max = FloatReading::kActive;
  logic.update(input);

  const LoadDemand requested = fullDemand();
  const LoadDemand clamped = clampDemand(requested, logic.verdict());
  HYDRO_CHECK_EQ(clamped.pump_pwm, requested.pump_pwm);
  HYDRO_CHECK(clamped.heater == LoadState::kOn);
  HYDRO_CHECK(clamped.light == LoadState::kOn);
  HYDRO_CHECK(clamped.fans == LoadState::kOn);
}

/// @brief Перелив не снимает защёлку низкого уровня.
HYDRO_TEST(SafetyOverflowTests, overflow_doesNotClearLatch) {
  SafetyLogic logic;
  SafetyInput input = normalInput();
  input.level_min = FloatReading::kActive;
  logic.update(input);

  input.level_min = FloatReading::kInactive;
  input.level_max = FloatReading::kActive;
  logic.update(input);

  HYDRO_CHECK(logic.isLatched());
  HYDRO_CHECK(logic.verdict().overflow);
  HYDRO_CHECK(!logic.verdict().pump_allowed);
}

/// @brief Фронты перелива сообщаются один раз.
HYDRO_TEST(SafetyOverflowTests, overflow_edgesReportedOnce) {
  SafetyLogic logic;
  SafetyInput input = normalInput();
  input.level_max = FloatReading::kActive;

  logic.update(input);
  HYDRO_CHECK(logic.verdict().overflow_started);
  HYDRO_CHECK(!logic.verdict().overflow_ended);

  logic.update(input);
  HYDRO_CHECK(!logic.verdict().overflow_started);

  input.level_max = FloatReading::kInactive;
  logic.update(input);
  HYDRO_CHECK(logic.verdict().overflow_ended);
  HYDRO_CHECK(!logic.verdict().overflow);
}

/// @brief Недостоверная температура блокирует только нагреватель.
HYDRO_TEST(SafetyInputTests, temperatureInvalid_blocksHeaterOnly) {
  SafetyLogic logic;
  SafetyInput input = normalInput();
  input.temperature_valid = false;
  logic.update(input);

  HYDRO_CHECK(!logic.verdict().heater_allowed);
  HYDRO_CHECK(logic.verdict().pump_allowed);
  HYDRO_CHECK(logic.verdict().watering_allowed);
}

/// @brief Недостоверное время блокирует автополив, но не насос как таковой.
HYDRO_TEST(SafetyInputTests, timeInvalid_blocksWateringOnly) {
  SafetyLogic logic;
  SafetyInput input = normalInput();
  input.time_valid = false;
  logic.update(input);

  HYDRO_CHECK(!logic.verdict().watering_allowed);
  HYDRO_CHECK(logic.verdict().pump_allowed);
  HYDRO_CHECK(logic.verdict().heater_allowed);
}

/// @brief Потеря модуля нагрузок требует безопасного состояния.
HYDRO_TEST(SafetyInputTests, criticalI2c_requiresSafeLoads) {
  SafetyLogic logic;
  SafetyInput input = normalInput();
  input.critical_i2c_failure = true;
  logic.update(input);

  HYDRO_CHECK(logic.verdict().loads_safe_required);

  const LoadDemand clamped = clampDemand(fullDemand(), logic.verdict());
  const LoadDemand safe = safeDemand();
  HYDRO_CHECK_EQ(clamped.pump_pwm, safe.pump_pwm);
  HYDRO_CHECK(clamped.heater == safe.heater);
  HYDRO_CHECK(clamped.light == safe.light);
  HYDRO_CHECK(clamped.fans == safe.fans);
  HYDRO_CHECK(clamped.compressor == safe.compressor);
}

/// @brief Защёлка обнуляет ШИМ насоса и выключает нагреватель.
HYDRO_TEST(SafetyClampTests, latched_zeroesPumpAndHeater) {
  SafetyLogic logic;
  SafetyInput input = normalInput();
  input.level_min = FloatReading::kActive;
  logic.update(input);

  const LoadDemand clamped = clampDemand(fullDemand(), logic.verdict());
  HYDRO_CHECK_EQ(clamped.pump_pwm, 0);
  HYDRO_CHECK(clamped.heater == LoadState::kOff);
  // Свет и вентиляторы защёлка не выключает: они не влияют на безопасность.
  HYDRO_CHECK(clamped.light == LoadState::kOn);
  HYDRO_CHECK(clamped.fans == LoadState::kOn);
}

/// @brief Отказ датчика выключает только нагреватель.
HYDRO_TEST(SafetyClampTests, temperatureInvalid_keepsPump) {
  SafetyLogic logic;
  SafetyInput input = normalInput();
  input.temperature_valid = false;
  logic.update(input);

  const LoadDemand clamped = clampDemand(fullDemand(), logic.verdict());
  HYDRO_CHECK(clamped.heater == LoadState::kOff);
  HYDRO_CHECK_EQ(clamped.pump_pwm, 4095);
}

/// @brief При нормальном состоянии набор не меняется.
HYDRO_TEST(SafetyClampTests, normalState_keepsDemand) {
  SafetyLogic logic;
  logic.update(normalInput());

  const LoadDemand requested = fullDemand();
  const LoadDemand clamped = clampDemand(requested, logic.verdict());
  HYDRO_CHECK_EQ(clamped.pump_pwm, requested.pump_pwm);
  HYDRO_CHECK(clamped.heater == requested.heater);
  HYDRO_CHECK(clamped.light == requested.light);
  HYDRO_CHECK(clamped.fans == requested.fans);
}

/// @brief Полярность поплавка определяет срабатывание.
HYDRO_TEST(SafetyFloatTests, isFloatActive_respectsPolarity) {
  HYDRO_CHECK(isFloatActive(false, false));
  HYDRO_CHECK(!isFloatActive(true, false));
  HYDRO_CHECK(isFloatActive(true, true));
  HYDRO_CHECK(!isFloatActive(false, true));
}

/// @brief Недостоверное чтение считается срабатыванием.
HYDRO_TEST(SafetyFloatTests, isFloatTriggered_treatsUnreliableAsActive) {
  HYDRO_CHECK(!isFloatTriggered(FloatReading::kInactive));
  HYDRO_CHECK(isFloatTriggered(FloatReading::kActive));
  HYDRO_CHECK(isFloatTriggered(FloatReading::kUnreliable));
}

}  // namespace