#include "hydro/pump/pump_cycle.hpp"

#include "test_framework.h"

namespace {

using hydro::pump::PumpCycle;
using hydro::pump::PumpPhase;

/// @brief До разрешения насос выключен.
HYDRO_TEST(PumpCycleTests, manualRun_startsImmediatelyAndUsesStageDuration) {
  PumpCycle cycle;
  cycle.configure(20, 5);
  cycle.update(0, true, false, 0);
  HYDRO_CHECK(cycle.startManualRun(1000));
  HYDRO_CHECK(cycle.isOn());
  HYDRO_CHECK(cycle.isManualRun());
  HYDRO_CHECK_EQ(cycle.remainingMs(1000), 20000u);
  cycle.update(21000, true, false, 0);
  HYDRO_CHECK(!cycle.isOn());
  HYDRO_CHECK(!cycle.isManualRun());
  HYDRO_CHECK(cycle.phase() == PumpPhase::kPaused);
}

HYDRO_TEST(PumpCycleTests, manualRun_cannotStartWhenAlreadyRunning) {
  PumpCycle cycle;
  cycle.configure(20, 5);
  cycle.update(0, true, false, 0);
  cycle.update(300000, true, false, 0);
  HYDRO_CHECK(!cycle.startManualRun(300001));
}

HYDRO_TEST(PumpCycleTests, disallowed_staysIdle) {
  PumpCycle cycle;
  cycle.configure(20, 5);
  cycle.update(0, false, false, 0);
  HYDRO_CHECK(!cycle.isOn());
  HYDRO_CHECK(cycle.phase() == PumpPhase::kIdle);
  HYDRO_CHECK_EQ(cycle.startsTotal(), 0);
}

/// @brief Цикл начинается с паузы, а не с полива.
///
/// @details Требование заказчика от 2026-11-21: после прошивки и после
/// перезагрузки насос не включается сразу.
HYDRO_TEST(PumpCycleTests, allowed_startsWithPause) {
  PumpCycle cycle;
  cycle.configure(20, 5);
  cycle.update(0, true, false, 0);
  HYDRO_CHECK(!cycle.isOn());
  HYDRO_CHECK(cycle.phase() == PumpPhase::kPaused);
  HYDRO_CHECK_EQ(cycle.startsTotal(), 0);
  HYDRO_CHECK_EQ(cycle.phaseDurationMs(), 300000u);
}

/// @brief Первый пуск происходит только по истечении паузы.
HYDRO_TEST(PumpCycleTests, firstStart_onlyAfterPause) {
  PumpCycle cycle;
  cycle.configure(20, 5);
  cycle.update(0, true, false, 0);
  cycle.update(300000 - 1, true, false, 0);
  HYDRO_CHECK(!cycle.isOn());
  HYDRO_CHECK_EQ(cycle.startsTotal(), 0);

  cycle.update(300000, true, false, 0);
  HYDRO_CHECK(cycle.isOn());
  HYDRO_CHECK_EQ(cycle.startsTotal(), 1);
  HYDRO_CHECK_EQ(cycle.startsInWindow(), 1);
  // Фактическая длительность выдержанной паузы доступна журналу.
  HYDRO_CHECK_EQ(cycle.lastPauseMs(), 300000u);
}

/// @brief По истечении рабочего интервала начинается пауза.
HYDRO_TEST(PumpCycleTests, afterRun_switchesToPause) {
  PumpCycle cycle;
  cycle.configure(20, 5);
  cycle.update(0, true, false, 0);
  cycle.update(300000, true, false, 0);
  HYDRO_CHECK(cycle.isOn());

  cycle.update(320000, true, false, 0);
  HYDRO_CHECK(!cycle.isOn());
  HYDRO_CHECK(cycle.phase() == PumpPhase::kPaused);
  HYDRO_CHECK_EQ(cycle.startsTotal(), 1);
  // Наработка последнего включения — это и есть время полива.
  HYDRO_CHECK_EQ(cycle.lastRunMs(), 20000u);
}

/// @brief Пауза в минутах отсчитывается до повторного включения.
HYDRO_TEST(PumpCycleTests, afterPause_restartsRun) {
  PumpCycle cycle;
  cycle.configure(20, 5);
  cycle.update(0, true, false, 0);
  cycle.update(300000, true, false, 0);  // пуск
  cycle.update(320000, true, false, 0);
  cycle.update(320000 + 300000 - 1, true, false, 0);
  HYDRO_CHECK(!cycle.isOn());
  cycle.update(320000 + 300000, true, false, 0);
  HYDRO_CHECK(cycle.isOn());
  HYDRO_CHECK_EQ(cycle.startsTotal(), 2);
  HYDRO_CHECK_EQ(cycle.startsInWindow(), 2);
}

/// @brief Закрытие окна выключает насос и сбрасывает фазу.
HYDRO_TEST(PumpCycleTests, windowClosed_stopsImmediately) {
  PumpCycle cycle;
  cycle.configure(20, 5);
  cycle.update(0, true, false, 0);
  cycle.update(300000, true, false, 0);  // насос работает
  HYDRO_CHECK(cycle.isOn());

  cycle.update(305000, false, false, 0);
  HYDRO_CHECK(!cycle.isOn());
  HYDRO_CHECK(cycle.phase() == PumpPhase::kIdle);
  // Наработка прерванного включения тоже сохраняется.
  HYDRO_CHECK_EQ(cycle.lastRunMs(), 5000u);
}

/// @brief После закрытия окна цикл снова начинается с паузы.
HYDRO_TEST(PumpCycleTests, windowReopened_startsPauseAgain) {
  PumpCycle cycle;
  cycle.configure(20, 5);
  cycle.update(0, true, false, 0);
  cycle.update(300000, true, false, 0);   // насос работает
  cycle.update(305000, false, false, 0);  // окно закрылось
  cycle.update(310000, true, false, 0);   // окно открылось снова

  HYDRO_CHECK(!cycle.isOn());
  HYDRO_CHECK(cycle.phase() == PumpPhase::kPaused);
  HYDRO_CHECK_EQ(cycle.startsTotal(), 1);     // нового пуска не было
  HYDRO_CHECK_EQ(cycle.startsInWindow(), 0);  // счётчик окна начат заново
}

/// @brief Нулевой рабочий интервал означает «полив отключён».
HYDRO_TEST(PumpCycleTests, zeroRun_neverStarts) {
  PumpCycle cycle;
  cycle.configure(0, 5);
  cycle.update(0, true, false, 0);
  cycle.update(300000, true, false, 0);
  cycle.update(301000, true, false, 0);
  HYDRO_CHECK(!cycle.isOn());
  HYDRO_CHECK_EQ(cycle.startsTotal(), 0);
}

/// @brief Остаток фазы уменьшается и обнуляется на границе.
HYDRO_TEST(PumpCycleTests, remainingMs_countsDown) {
  PumpCycle cycle;
  cycle.configure(20, 5);
  cycle.update(1000, true, false, 0);
  HYDRO_CHECK_EQ(cycle.remainingMs(1000), 300000u);
  HYDRO_CHECK_EQ(cycle.remainingMs(11000), 290000u);

  cycle.update(301000, true, false, 0);  // пуск
  HYDRO_CHECK_EQ(cycle.remainingMs(301000), 20000u);
}

/// @brief Удержание замораживает паузу, а не начинает её заново.
///
/// @details Инцидент 2026-11-22: пятисекундная потеря модулей 0x08/0x09 в
/// 09:20:13 обнулила паузу 8 часов — полив сдвинулся с 14:00 на 17:20. Теперь
/// выдержанное время сохраняется, а часы паузы на время удержания стоят.
HYDRO_TEST(PumpCycleTests, hold_freezePause_keepsElapsed) {
  PumpCycle cycle;
  cycle.configure(20, 480);
  cycle.update(0, true, false, 0);
  // Прошло 3 ч 20 мин паузы — ровно столько было выдержано до сбоя.
  const uint32_t elapsed_before = 3u * 3600u * 1000u + 20u * 60u * 1000u;
  cycle.update(elapsed_before, true, false, 0);
  HYDRO_CHECK_EQ(cycle.elapsedMs(elapsed_before), elapsed_before);

  // Сбой I²C в этот момент: удержание. Таймеры стоят, насос выключен.
  cycle.update(elapsed_before, true, true, 0);
  HYDRO_CHECK(!cycle.isOn());
  HYDRO_CHECK(cycle.phase() == PumpPhase::kPaused);
  HYDRO_CHECK_EQ(cycle.elapsedMs(elapsed_before + 5000u), elapsed_before);

  // Связь вернулась, удержание кончилось через 15 с.
  const uint32_t resume_ms = elapsed_before + 15000u;
  cycle.update(resume_ms, true, false, 0);
  // Выдержанное время не потеряно: пауза продолжается с места остановки.
  HYDRO_CHECK_EQ(cycle.elapsedMs(resume_ms), elapsed_before);
  HYDRO_CHECK_EQ(cycle.remainingMs(resume_ms), 480u * 60000u - elapsed_before);

  // Через оставшиеся 4 ч 40 мин насос включается — как если бы сбоя не было.
  const uint32_t start_ms = resume_ms + (480u * 60000u - elapsed_before);
  cycle.update(start_ms, true, false, 0);
  HYDRO_CHECK(cycle.isOn());
  HYDRO_CHECK_EQ(cycle.startsTotal(), 1);
}

/// @brief Удержание посреди полива: пуск не теряется, насос продолжает после.
HYDRO_TEST(PumpCycleTests, hold_duringRun_stopsAndResumes) {
  PumpCycle cycle;
  cycle.configure(20, 5);
  cycle.update(0, true, false, 0);
  cycle.update(300000, true, false, 0);  // пуск
  HYDRO_CHECK(cycle.isOn());

  // Сбой на 5-й секунде полива: насос выключен, наработка попала в счётчик.
  cycle.update(305000, true, true, 0);
  HYDRO_CHECK(!cycle.isOn());
  HYDRO_CHECK_EQ(cycle.lastRunMs(), 5000u);
  // Монитор не должен показывать «работа» при выключенном насосе.
  HYDRO_CHECK(cycle.phase() == PumpPhase::kPaused);

  // Удержание 15 с: рабочий интервал продолжается, остаток не съеден.
  const uint32_t resume_ms = 320000;
  cycle.update(resume_ms, true, false, 0);
  HYDRO_CHECK(cycle.isOn());
  HYDRO_CHECK_EQ(cycle.elapsedMs(resume_ms), 5000u);
  HYDRO_CHECK_EQ(cycle.lastPauseMs(), 15000u);  // простой попал в журнал

  // Оставшиеся 15 с полива отработаны — снова пауза.
  cycle.update(resume_ms + 15000u, true, false, 0);
  HYDRO_CHECK(!cycle.isOn());
  HYDRO_CHECK_EQ(cycle.startsTotal(), 1);  // пуск один, а не два
  HYDRO_CHECK_EQ(cycle.lastRunMs(), 20000u);
}

/// @brief Удержание не отменяет закрытие окна: фаза сбрасывается.
HYDRO_TEST(PumpCycleTests, holdThenWindowClosed_entersIdle) {
  PumpCycle cycle;
  cycle.configure(20, 5);
  cycle.update(0, true, false, 0);
  cycle.update(100000, true, true, 0);   // удержание: пауза замерла
  cycle.update(110000, false, true, 0);  // окно закрылось во время удержания

  HYDRO_CHECK(!cycle.isOn());
  HYDRO_CHECK(cycle.phase() == PumpPhase::kIdle);

  // Окно открылось снова — цикл начинается с паузы, а не с середины.
  cycle.update(120000, true, false, 0);
  HYDRO_CHECK(cycle.phase() == PumpPhase::kPaused);
  HYDRO_CHECK_EQ(cycle.elapsedMs(120000), 0u);
}

/// @brief Удержание до открытия окна: пауза начинается после него, а не съедается.
HYDRO_TEST(PumpCycleTests, holdBeforeAllow_startsPauseAfterHold) {
  PumpCycle cycle;
  cycle.configure(20, 5);
  cycle.update(0, true, true, 0);  // удержание сразу после старта
  cycle.update(15000, true, true, 0);
  HYDRO_CHECK(cycle.phase() == PumpPhase::kIdle);

  cycle.update(20000, true, false, 0);  // удержание кончилось
  HYDRO_CHECK(cycle.phase() == PumpPhase::kPaused);
  HYDRO_CHECK_EQ(cycle.remainingMs(20000), 300000u);
}

/// @brief Переполнение millis() не ломает цикл.
HYDRO_TEST(PumpCycleTests, millisOverflow_keepsWorking) {
  PumpCycle cycle;
  cycle.configure(20, 5);
  const uint32_t start = 0xFFFFFF00u;  // за 256 мс до переполнения
  cycle.update(start, true, false, 0);
  HYDRO_CHECK(cycle.phase() == PumpPhase::kPaused);

  // Прошло 260 мс, счётчик перешёл через ноль: пауза ещё не истекла.
  cycle.update(0x00000004u, true, false, 0);
  HYDRO_CHECK(!cycle.isOn());

  // Прошло 5 минут от начала паузы: насос включается.
  cycle.update(static_cast<uint32_t>(start + 300000u), true, false, 0);
  HYDRO_CHECK(cycle.isOn());

  // Прошло 20 с работы: снова пауза.
  cycle.update(static_cast<uint32_t>(start + 320000u), true, false, 0);
  HYDRO_CHECK(!cycle.isOn());
  HYDRO_CHECK(cycle.phase() == PumpPhase::kPaused);
}

/// @brief Суточный счётчик: смена даты обнуляет, недостоверное время — нет.
HYDRO_TEST(PumpCycleTests, startsToday_resetsOnNewDay) {
  PumpCycle cycle;
  cycle.configure(20, 5);
  cycle.update(0, true, false, 20261120);       // пауза
  cycle.update(300000, true, false, 20261120);  // пуск №1
  cycle.update(320000, true, false, 20261120);  // пауза
  cycle.update(620000, true, false, 20261120);  // пуск №2
  HYDRO_CHECK_EQ(cycle.startsToday(), 2);
  // Полночь: сутки сменились.
  cycle.update(621000, true, false, 20261121);
  HYDRO_CHECK_EQ(cycle.startsToday(), 0);
  // Всего пусков сброс не затрагивает: это счётчик с момента включения.
  HYDRO_CHECK_EQ(cycle.startsTotal(), 2);
  HYDRO_CHECK_EQ(cycle.startsInWindow(), 2);
}

/// @brief Недостоверное время (day_stamp = 0) счётчик не сбрасывает.
HYDRO_TEST(PumpCycleTests, startsToday_keptWhenTimeUnreliable) {
  PumpCycle cycle;
  cycle.configure(20, 5);
  cycle.update(0, true, false, 20261120);
  cycle.update(300000, true, false, 20261120);  // пуск
  HYDRO_CHECK_EQ(cycle.startsToday(), 1);
  cycle.update(301000, true, false, 0);
  HYDRO_CHECK_EQ(cycle.startsToday(), 1);
}

/// @brief Таймеры: прошло и осталось в пределах фазы, затем кламп.
HYDRO_TEST(PumpCycleTests, timers_trackPhase) {
  PumpCycle cycle;
  cycle.configure(20, 5);
  cycle.update(0, true, false, 0);
  HYDRO_CHECK_EQ(cycle.phaseDurationMs(), 300000u);
  HYDRO_CHECK_EQ(cycle.elapsedMs(0), 0u);
  HYDRO_CHECK_EQ(cycle.remainingMs(0), 300000u);
  HYDRO_CHECK_EQ(cycle.elapsedMs(5000), 5000u);
  HYDRO_CHECK_EQ(cycle.remainingMs(5000), 295000u);
  // Фаза переключилась ровно на границе: счётчики относятся к работе.
  cycle.update(300000, true, false, 0);
  HYDRO_CHECK_EQ(cycle.phase(), PumpPhase::kRunning);
  HYDRO_CHECK_EQ(cycle.phaseDurationMs(), 20000u);
  HYDRO_CHECK_EQ(cycle.elapsedMs(300000), 0u);
  HYDRO_CHECK_EQ(cycle.remainingMs(305000), 15000u);
  // Отставание цикла: elapsed не превышает длительность фазы.
  HYDRO_CHECK_EQ(cycle.elapsedMs(300000u + 10u * 20000u), 20000u);
}

/// @brief Настроенные интервалы отдаются наружу для страницы монитора.
HYDRO_TEST(PumpCycleTests, configuredIntervals_exposed) {
  PumpCycle cycle;
  cycle.configure(40, 120);
  HYDRO_CHECK_EQ(cycle.runSeconds(), 40);
  HYDRO_CHECK_EQ(cycle.pauseMinutes(), 120);
}

}  // namespace