#include "hydro/diag/wifi_impact.hpp"

#include "test_framework.h"

namespace {

using hydro::diag::kWifiImpactPhases;
using hydro::diag::WifiImpactAction;
using hydro::diag::WifiImpactPlan;
using hydro::diag::WifiImpactStep;

/// @brief До begin() расписание молчит.
HYDRO_TEST(WifiImpactTests, beforeBegin_noAction) {
  WifiImpactPlan plan;
  const WifiImpactStep step = plan.update(1000);
  HYDRO_CHECK(step.action == WifiImpactAction::kNone);
  HYDRO_CHECK(!plan.isFinished());
}

/// @brief Первое окно — с радио: опыт не выключает его сам по себе.
HYDRO_TEST(WifiImpactTests, firstPhase_keepsWifiOn) {
  WifiImpactPlan plan;
  plan.begin(0);
  HYDRO_CHECK(plan.isWifiOn());
  HYDRO_CHECK(!plan.isFinished());
  HYDRO_CHECK_EQ(plan.phaseIndex(), 0u);
  HYDRO_CHECK_EQ(plan.remainingMs(0), kWifiImpactPhases[0].duration_ms);
  const WifiImpactStep step = plan.update(kWifiImpactPhases[0].duration_ms - 1);
  HYDRO_CHECK(step.action == WifiImpactAction::kNone);
}

/// @brief На границе первого окна радио выключается.
HYDRO_TEST(WifiImpactTests, phaseEnd_suspendsWifi) {
  WifiImpactPlan plan;
  plan.begin(0);
  const WifiImpactStep step = plan.update(kWifiImpactPhases[0].duration_ms);
  HYDRO_CHECK(step.action == WifiImpactAction::kSuspendWifi);
  HYDRO_CHECK_EQ(step.finished_phase, 0u);
  HYDRO_CHECK(!plan.isWifiOn());
  HYDRO_CHECK_EQ(plan.phaseIndex(), 1u);
}

/// @brief Полный цикл: вкл → выкл → вкл → выкл → готово.
HYDRO_TEST(WifiImpactTests, fullCycle_endsWithFinishingAction) {
  WifiImpactPlan plan;
  plan.begin(0);
  uint32_t now = 0;
  const WifiImpactAction expected[4] = {
      WifiImpactAction::kSuspendWifi, WifiImpactAction::kResumeWifi, WifiImpactAction::kSuspendWifi,
      WifiImpactAction::kFinished};
  for (uint8_t i = 0; i < 4; ++i) {
    now += kWifiImpactPhases[i].duration_ms;
    const WifiImpactStep step = plan.update(now);
    HYDRO_CHECK(step.action == expected[i]);
    HYDRO_CHECK_EQ(step.finished_phase, i);
  }
  HYDRO_CHECK(plan.isFinished());
  // После опыта радио обязано остаться включённым.
  HYDRO_CHECK(plan.isWifiOn());
  HYDRO_CHECK_EQ(plan.remainingMs(now + 60000), 0u);
}

/// @brief Лишние вызовы после завершения ничего не делают.
HYDRO_TEST(WifiImpactTests, afterFinish_staysQuiet) {
  WifiImpactPlan plan;
  plan.begin(0);
  uint32_t now = 0;
  for (uint8_t i = 0; i < 4; ++i) {
    now += kWifiImpactPhases[i].duration_ms;
    plan.update(now);
  }
  const WifiImpactStep step = plan.update(now + 3600000u);
  HYDRO_CHECK(step.action == WifiImpactAction::kNone);
  HYDRO_CHECK(plan.isFinished());
}

/// @brief Запоздалая граница сдвигает окно, а не перескакивает его.
///
/// @details Если цикл задержался, окно начинается с момента, когда его заметили,
/// и проходит целиком. Расписание удлиняется, но ни одно окно не пропадает:
/// иначе опыт мог бы «перепрыгнуть» именно окно без радио и остаться пустым.
HYDRO_TEST(WifiImpactTests, lateBoundary_advancesExactlyOnePhase) {
  WifiImpactPlan plan;
  plan.begin(0);
  const uint32_t late = 3600000u;  // цикл задержался на час
  const WifiImpactStep step = plan.update(late);
  HYDRO_CHECK(step.action == WifiImpactAction::kSuspendWifi);
  HYDRO_CHECK_EQ(step.finished_phase, 0u);
  HYDRO_CHECK_EQ(plan.phaseIndex(), 1u);
  // Следующий вызов в тот же момент ничего не меняет: окно только началось.
  HYDRO_CHECK(plan.update(late).action == WifiImpactAction::kNone);
  HYDRO_CHECK_EQ(plan.remainingMs(late), kWifiImpactPhases[1].duration_ms);
}

/// @brief Переполнение millis() не ломает расписание.
HYDRO_TEST(WifiImpactTests, millisOverflow_keepsSchedule) {
  WifiImpactPlan plan;
  const uint32_t start = 0xFFFFFF00u;
  plan.begin(start);
  const uint32_t boundary = start + kWifiImpactPhases[0].duration_ms;
  const WifiImpactStep step = plan.update(boundary);
  HYDRO_CHECK(step.action == WifiImpactAction::kSuspendWifi);
  HYDRO_CHECK_EQ(plan.remainingMs(boundary), kWifiImpactPhases[1].duration_ms);
}

/// @brief Доля удачных чтений считается в промилле, а не в процентах.
///
/// @details Именно эти числа попали в журнал 2026-11-22: проценты округлялись
/// до нуля и не показывали разницу между окнами.
HYDRO_TEST(WifiImpactTests, hitRate_measuredWindows) {
  // Окно с Wi-Fi: 1 попадание на 378 чтений.
  HYDRO_CHECK_EQ(hydro::diag::hitRatePerMille(378, 1), 2);
  // Окно без Wi-Fi: 5 попаданий на 918 чтений.
  HYDRO_CHECK_EQ(hydro::diag::hitRatePerMille(918, 5), 5);
}

/// @brief Границы и защита от неверных входов.
HYDRO_TEST(WifiImpactTests, hitRate_boundaries) {
  HYDRO_CHECK_EQ(hydro::diag::hitRatePerMille(0, 0), 0);           // делить не на что
  HYDRO_CHECK_EQ(hydro::diag::hitRatePerMille(1000, 0), 0);        // ни одного попадания
  HYDRO_CHECK_EQ(hydro::diag::hitRatePerMille(1000, 1000), 1000);  // все удачные
  HYDRO_CHECK_EQ(hydro::diag::hitRatePerMille(10, 50), 1000);      // попаданий больше чтений
  HYDRO_CHECK_EQ(hydro::diag::hitRatePerMille(0xFFFFFFFFu, 0xFFFFFFFFu), 1000);
}

}  // namespace