#include "hydro/automation/automation.hpp"

#include "test_framework.h"

namespace {

using hydro::automation::Automation;
using hydro::automation::AutomationStatus;
using hydro::relays::LoadState;
using hydro::settings::kDefaults;
using hydro::settings::Settings;
using hydro::time::DateTime;

/// @brief Момент после удержания: автоматика уже работает штатно.
constexpr uint32_t kAfterHold = hydro::automation::kHoldOffMs + 1000u;

/// @brief Пауза стадии 1 по умолчанию, мс.
///
/// @details Цикл полива начинается с паузы (требование 2026-11-21), поэтому
/// пуск наступает только через это время.
constexpr uint32_t kStage0PauseMs = 480u * 60000u;

/// @brief Местное время с заданным часом и минутой.
DateTime at(uint8_t hour, uint8_t minute) {
  DateTime value;
  value.year = 2026;
  value.month = 1;
  value.day = 5;
  value.hour = hour;
  value.minute = minute;
  value.second = 0;
  return value;
}

/// @brief Днём внутри окна работают свет, насос, вентиляторы, нагрев и компрессор.
HYDRO_TEST(AutomationTests, dayInsideWindow_runsAll) {
  Automation automation(kDefaults);
  automation.update(kAfterHold, at(12, 0), true, 190, true, true);

  // Первая фаза — пауза: полив начинается не сразу после удержания. Остальные
  // нагрузки работают штатно.
  HYDRO_CHECK_EQ(automation.demand().pump_pwm, 0);
  HYDRO_CHECK(automation.demand().light == LoadState::kOn);
  HYDRO_CHECK(automation.demand().heater == LoadState::kOn);
  HYDRO_CHECK(automation.demand().fans == LoadState::kOn);
  HYDRO_CHECK(automation.demand().compressor == LoadState::kOn);

  automation.update(kAfterHold + kStage0PauseMs, at(12, 0), true, 190, true, true);
  HYDRO_CHECK_EQ(automation.demand().pump_pwm, kDefaults.pump_pwm_level);

  const AutomationStatus& status = automation.status();
  HYDRO_CHECK(status.window_open);
  HYDRO_CHECK(!status.night);
  HYDRO_CHECK(status.light_on);
}

/// @brief Ночью вне окон свет и насос выключены, компрессор работает.
HYDRO_TEST(AutomationTests, nightOutsideWindow_stopsLightAndPump) {
  Automation automation(kDefaults);
  automation.update(0, at(23, 0), true, 190, true, true);

  const hydro::relays::LoadDemand& demand = automation.demand();
  HYDRO_CHECK(demand.light == LoadState::kOff);
  HYDRO_CHECK_EQ(demand.pump_pwm, 0);
  HYDRO_CHECK(demand.compressor == LoadState::kOn);
  HYDRO_CHECK(automation.status().night);
  HYDRO_CHECK(!automation.status().window_open);
}

/// @brief Без достоверного времени полив запрещён, но свет не мигает.
HYDRO_TEST(AutomationTests, invalidTime_stopsPumpAndHoldsLight) {
  Automation automation(kDefaults);
  automation.update(kAfterHold, at(12, 0), true, 190, true, true);  // день: свет включён
  HYDRO_CHECK(automation.demand().light == LoadState::kOn);
  automation.update(kAfterHold + kStage0PauseMs, at(12, 0), true, 190, true, true);
  HYDRO_CHECK_EQ(automation.demand().pump_pwm, kDefaults.pump_pwm_level);

  automation.update(kAfterHold + kStage0PauseMs + 1000u, at(12, 0), false, 190, true, true);
  // Свет удерживается: выключать его на каждый сбой часов нельзя — реле
  // щёлкало бы вместе с миганием признака (инцидент 2026-11-21).
  HYDRO_CHECK(automation.demand().light == LoadState::kOn);
  HYDRO_CHECK_EQ(automation.demand().pump_pwm, 0);
  HYDRO_CHECK(!automation.status().window_open);
}

/// @brief Без достоверного времени состояние вентиляторов удерживается.
HYDRO_TEST(AutomationTests, invalidTime_holdsFansState) {
  Automation automation(kDefaults);
  automation.update(kAfterHold, at(12, 0), true, 190, true, true);
  HYDRO_CHECK(automation.demand().fans == LoadState::kOn);

  automation.update(kAfterHold + 1000u, at(12, 0), false, 190, true, true);
  HYDRO_CHECK(automation.demand().fans == LoadState::kOn);
}

/// @brief Запрет безопасности останавливает насос.
HYDRO_TEST(AutomationTests, pumpNotPermitted_stopsPump) {
  Automation automation(kDefaults);
  automation.update(kAfterHold, at(12, 0), true, 190, true, false);
  HYDRO_CHECK_EQ(automation.demand().pump_pwm, 0);
}

/// @brief Нулевой уровень ШИМ означает отключённый полив.
HYDRO_TEST(AutomationTests, zeroPwm_disablesPump) {
  Settings settings = kDefaults;
  settings.pump_pwm_level = 0;

  Automation automation(settings);
  automation.update(kAfterHold, at(12, 0), true, 190, true, true);
  HYDRO_CHECK_EQ(automation.demand().pump_pwm, 0);
}

/// @brief По истечении рабочего интервала стадии насос выключается.
HYDRO_TEST(AutomationTests, pumpCycle_usesStageRunSeconds) {
  Automation automation(kDefaults);
  const uint32_t run_ms = static_cast<uint32_t>(kDefaults.stages[0].run_seconds) * 1000u;

  automation.update(kAfterHold, at(12, 0), true, 190, true, true);
  HYDRO_CHECK_EQ(automation.demand().pump_pwm, 0);  // сначала пауза

  automation.update(kAfterHold + kStage0PauseMs, at(12, 0), true, 190, true, true);
  HYDRO_CHECK_EQ(automation.demand().pump_pwm, kDefaults.pump_pwm_level);

  automation.update(kAfterHold + kStage0PauseMs + run_ms, at(12, 0), true, 190, true, true);
  HYDRO_CHECK_EQ(automation.demand().pump_pwm, 0);
  HYDRO_CHECK_EQ(automation.status().pump_last_run_ms, run_ms);
}

/// @brief Календарный режим выбирает стадию по дате начала.
HYDRO_TEST(AutomationTests, calendarMode_selectsStage) {
  Settings settings = kDefaults;
  settings.stage_mode = hydro::settings::StageMode::kCalendar;
  settings.grow_start_year = 2026;
  settings.grow_start_month = 1;
  settings.grow_start_day = 1;
  settings.stage1_days = 3;
  settings.stage2_days = 3;

  Automation automation(settings);
  automation.update(kAfterHold, at(12, 0), true, 190, true, true);
  HYDRO_CHECK_EQ(automation.stageIndex(), 1);  // 2026-01-05 — день 5
  HYDRO_CHECK_EQ(automation.status().day_number, 5);
  HYDRO_CHECK(automation.status().calendar_used);
  HYDRO_CHECK(automation.status().calendar_valid);
}

/// @brief Ручной режим берёт стадию из настроек.
HYDRO_TEST(AutomationTests, manualMode_usesConfiguredStage) {
  Settings settings = kDefaults;
  settings.stage_mode = hydro::settings::StageMode::kManual;
  settings.manual_stage = 2;

  Automation automation(settings);
  automation.update(kAfterHold, at(12, 0), true, 190, true, true);
  HYDRO_CHECK_EQ(automation.stageIndex(), 2);
}

/// @brief Смена настроек не сбрасывает счётчики пусков.
HYDRO_TEST(AutomationTests, reconfigure_keepsCounters) {
  Automation automation(kDefaults);
  automation.update(kAfterHold, at(12, 0), true, 190, true, true);
  automation.update(kAfterHold + kStage0PauseMs, at(12, 0), true, 190, true, true);  // пуск
  const uint32_t before = automation.status().pump_starts_total;
  HYDRO_CHECK_EQ(before, 1);

  Settings settings = kDefaults;
  settings.stages[0].run_seconds = 25;
  automation.configure(settings);
  automation.update(kAfterHold + kStage0PauseMs + 1000u, at(12, 0), true, 190, true, true);
  HYDRO_CHECK_EQ(automation.status().pump_starts_total, before);
}

/// @brief Сразу после старта автоматика ничего не включает.
///
/// @details Инцидент 2026-11-21: насос стартовал на 0,6 с после перезагрузки,
/// потому что окно полива было открыто. Требование заказчика — после старта не
/// включать ничего.
HYDRO_TEST(AutomationTests, holdOff_afterStart_keepsAllLoadsOff) {
  Automation automation(kDefaults);

  automation.update(0, at(12, 0), true, 190, true, true);
  HYDRO_CHECK(automation.demand().light == LoadState::kOff);
  HYDRO_CHECK(automation.demand().fans == LoadState::kOff);
  HYDRO_CHECK(automation.demand().heater == LoadState::kOff);
  HYDRO_CHECK_EQ(automation.demand().pump_pwm, 0);
  HYDRO_CHECK(automation.status().hold_remaining_ms > 0);

  // Внутри удержания окно открыто, но насос так и не запускается и не считает пуск.
  automation.update(kAfterHold - 2000u, at(12, 0), true, 190, true, true);
  HYDRO_CHECK_EQ(automation.demand().pump_pwm, 0);
  HYDRO_CHECK_EQ(automation.status().pump_starts_total, 0);
  HYDRO_CHECK(automation.status().window_open);
}

/// @brief По истечении удержания автоматика возобновляет работу, но полив — с паузы.
HYDRO_TEST(AutomationTests, holdOff_expires_automationResumes) {
  Automation automation(kDefaults);

  automation.update(0, at(12, 0), true, 190, true, true);
  HYDRO_CHECK_EQ(automation.demand().pump_pwm, 0);

  automation.update(kAfterHold, at(12, 0), true, 190, true, true);
  HYDRO_CHECK_EQ(automation.status().hold_remaining_ms, 0u);
  HYDRO_CHECK(automation.demand().light == LoadState::kOn);
  // Свет включается сразу, насос — только после паузы.
  HYDRO_CHECK_EQ(automation.demand().pump_pwm, 0);
  HYDRO_CHECK(automation.status().pump_phase == hydro::pump::PumpPhase::kPaused);

  automation.update(kAfterHold + kStage0PauseMs, at(12, 0), true, 190, true, true);
  HYDRO_CHECK_EQ(automation.demand().pump_pwm, kDefaults.pump_pwm_level);
}

/// @brief Удержание продлевается, пока защита требует безопасного состояния.
HYDRO_TEST(AutomationTests, holdOff_rearmed_keepsLoadsOff) {
  Automation automation(kDefaults);
  automation.update(kAfterHold, at(12, 0), true, 190, true, true);
  automation.update(kAfterHold + kStage0PauseMs, at(12, 0), true, 190, true, true);
  HYDRO_CHECK_EQ(automation.demand().pump_pwm, kDefaults.pump_pwm_level);

  automation.holdOff(kAfterHold + kStage0PauseMs);  // потеря модулей: снова удержание
  automation.update(kAfterHold + kStage0PauseMs + 100u, at(12, 0), true, 190, true, true);
  HYDRO_CHECK_EQ(automation.demand().pump_pwm, 0);
  HYDRO_CHECK(automation.demand().light == LoadState::kOff);
  HYDRO_CHECK(automation.status().hold_remaining_ms > 0);
}

/// @brief Сбой I²C с удержанием не сдвигает полив: цикл замораживается.
///
/// @details Инцидент 2026-11-22: в 09:20:13 пропали 0x08 и 0x09 на пять секунд,
/// удержание обнулило паузу 8 часов, и первый полив съехал с 14:00 на 17:20 при
/// живом оборудовании. Проверяется, что выдержанная пауза сохраняется.
HYDRO_TEST(AutomationTests, holdOff_duringPause_doesNotShiftWatering) {
  Automation automation(kDefaults);
  // Пауза стартует в 10:00 (день, окно открыто).
  automation.update(kAfterHold, at(10, 0), true, 190, true, true);
  HYDRO_CHECK(automation.status().pump_phase == hydro::pump::PumpPhase::kPaused);

  // Прошло 4 часа паузы — сбой модулей нагрузок, удержание 15 с.
  const uint32_t four_hours = 4u * 3600u * 1000u;
  const uint32_t before_fault = kAfterHold + four_hours;
  automation.update(before_fault, at(14, 0), true, 190, true, true);
  // Так же, как в main(): удержание взводится и применяется на одном проходе.
  automation.holdOff(before_fault);
  automation.update(before_fault, at(14, 0), true, 190, true, true);
  HYDRO_CHECK_EQ(automation.demand().pump_pwm, 0);  // насос стоит на удержании
  HYDRO_CHECK_EQ(automation.status().pump_elapsed_ms, four_hours);

  // Связь вернулась: пауза продолжается с 4 часов, а не начинается заново.
  const uint32_t after_hold = before_fault + hydro::automation::kHoldOffMs + 1000u;
  automation.update(after_hold, at(14, 0), true, 190, true, true);
  HYDRO_CHECK_EQ(automation.status().pump_elapsed_ms, four_hours);
  HYDRO_CHECK_EQ(automation.status().pump_starts_total, 0);
  // Остаток паузы стадии 1 — 8 ч минус выдержанные 4 ч.
  HYDRO_CHECK_EQ(automation.status().pump_remaining_ms, kStage0PauseMs - four_hours);

  // Полив наступает через остаток паузы, а не через полные 8 часов.
  automation.update(after_hold + (kStage0PauseMs - four_hours), at(18, 0), true, 190, true, true);
  HYDRO_CHECK_EQ(automation.demand().pump_pwm, kDefaults.pump_pwm_level);
  HYDRO_CHECK_EQ(automation.status().pump_starts_total, 1);
}

}  // namespace

/// @brief Сбой часов не меняет стадию выращивания.
///
/// @details Инцидент 2026-11-21: мусорное чтение RTC подменяло дату, стадия
/// уезжала в 0, вместе с ней менялись длительности полива, и в журнале
/// появлялись строки `auto/stage 2` → `auto/stage 0` подряд.
HYDRO_TEST(AutomationTests, unreliableTime_keepsStage) {
  Settings settings = kDefaults;
  settings.stage_mode = hydro::settings::StageMode::kCalendar;
  settings.grow_start_year = 2026;
  settings.grow_start_month = 1;
  settings.grow_start_day = 1;
  settings.stage1_days = 3;
  settings.stage2_days = 3;

  Automation automation(settings);
  automation.update(kAfterHold, at(12, 0), true, 190, true, true);
  HYDRO_CHECK_EQ(automation.stageIndex(), 1);  // 2026-01-05 — день 5

  DateTime garbage{};
  garbage.year = 2165;
  garbage.month = 165;
  garbage.day = 165;
  automation.update(kAfterHold + 1000u, garbage, false, 190, true, true);

  HYDRO_CHECK_EQ(automation.stageIndex(), 1);
  HYDRO_CHECK(!automation.status().calendar_valid);
}
