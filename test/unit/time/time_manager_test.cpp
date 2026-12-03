#include "hydro/time/time_manager.hpp"

#include "fake_clock_source.hpp"
#include "test_framework.h"

namespace {

using hydro::test::FakeClock;
using hydro::time::compare;
using hydro::time::DateTime;
using hydro::time::isValid;
using hydro::time::TimeManager;
using hydro::time::TimeStatus;

/// @brief Без источника время недостоверно.
HYDRO_TEST(TimeManagerSource, noSource_reportsNoSource) {
  TimeManager manager(nullptr);
  HYDRO_CHECK_EQ(static_cast<int>(manager.refresh(0)), static_cast<int>(TimeStatus::kNoSource));
  HYDRO_CHECK(!manager.isReliable());
}

/// @brief Корректное время RTC принимается и делает время достоверным.
HYDRO_TEST(TimeManagerSource, validRtcTime_isReliable) {
  FakeClock clock;
  clock.value = {2026, 11, 20, 9, 15, 30};
  TimeManager manager(&clock);

  HYDRO_CHECK_EQ(static_cast<int>(manager.refresh(0)), static_cast<int>(TimeStatus::kOk));
  HYDRO_CHECK(manager.isReliable());
  HYDRO_CHECK_EQ(compare(manager.current(), clock.value), 0);
  HYDRO_CHECK_EQ(clock.read_count, 1);
}

/// @brief Отказ чтения делает время недостоверным.
HYDRO_TEST(TimeManagerSource, readFailure_isNotReliable) {
  FakeClock clock;
  clock.fail_read = true;
  TimeManager manager(&clock);

  HYDRO_CHECK_EQ(static_cast<int>(manager.refresh(0)), static_cast<int>(TimeStatus::kReadFailed));
  HYDRO_CHECK(!manager.isReliable());
}

/// @brief Севшая батарея RTC даёт 2000-01-01: это недостоверное время.
HYDRO_TEST(TimeManagerSource, invalidRtcTime_isNotReliable) {
  FakeClock clock;
  clock.value = {2000, 1, 1, 0, 0, 0};
  TimeManager manager(&clock);

  HYDRO_CHECK_EQ(static_cast<int>(manager.refresh(0)), static_cast<int>(TimeStatus::kInvalidTime));
  HYDRO_CHECK(!manager.isReliable());
}

/// @brief Одиночный отказ чтения не делает время недостоверным: идёт карантин.
HYDRO_TEST(TimeManagerSource, singleReadFailure_keepsReliableInGrace) {
  FakeClock clock;
  TimeManager manager(&clock);
  manager.refresh(0);
  HYDRO_CHECK(manager.isReliable());
  HYDRO_CHECK(!manager.isSuspect());

  clock.fail_read = true;
  manager.refresh(1000);
  HYDRO_CHECK(manager.isReliable());
  HYDRO_CHECK(manager.isSuspect());
  HYDRO_CHECK_EQ(static_cast<int>(manager.lastStatus()), static_cast<int>(TimeStatus::kReadFailed));
}

/// @brief После карантина включается резерв NTP вместо немедленной остановки.
HYDRO_TEST(TimeManagerSource, graceExpires_entersNetworkFallback) {
  FakeClock clock;
  TimeManager manager(&clock);
  manager.refresh(0);

  clock.fail_read = true;
  manager.refresh(1000);  // карантин начался здесь
  HYDRO_CHECK(manager.isSuspect());

  const uint32_t just_before = 1000u + hydro::time::kClockGraceMs - 1u;
  manager.refresh(just_before);
  HYDRO_CHECK(manager.isReliable());
  HYDRO_CHECK(!manager.isNetworkFallback());
  HYDRO_CHECK_EQ(manager.graceRemainingMs(just_before), 1u);

  // После карантина текущая фаза не сбрасывается: начинается резервное окно.
  const uint32_t fallback_start = 1000u + hydro::time::kClockGraceMs;
  manager.refresh(fallback_start);
  HYDRO_CHECK(manager.isReliable());
  HYDRO_CHECK(manager.isNetworkFallback());
  HYDRO_CHECK_EQ(manager.graceRemainingMs(fallback_start), hydro::time::kNetworkFallbackMs);

  // Резерв работает до конца своего отдельного окна.
  const uint32_t before_stop = fallback_start + hydro::time::kNetworkFallbackMs - 1u;
  manager.refresh(before_stop);
  HYDRO_CHECK(manager.isReliable());
  HYDRO_CHECK_EQ(manager.networkFallbackRemainingMs(before_stop), 1u);

  const uint32_t after = fallback_start + hydro::time::kNetworkFallbackMs;
  manager.refresh(after);
  HYDRO_CHECK(!manager.isReliable());
  HYDRO_CHECK_EQ(manager.graceRemainingMs(after), 0u);
}

/// @brief Сетевой эталон продлевает NTP-фолбэк и не снимает подозрение RTC.
HYDRO_TEST(TimeManagerReference, networkReference_extendsFallback) {
  FakeClock clock;
  TimeManager manager(&clock);
  manager.refresh(0);

  clock.fail_read = true;
  manager.refresh(1000);
  const uint32_t fallback_start = 1000u + hydro::time::kClockGraceMs;
  manager.refresh(fallback_start);
  HYDRO_CHECK(manager.isNetworkFallback());

  const DateTime network = {2026, 11, 20, 12, 30, 0};
  const uint32_t sync_ms = fallback_start + 5u * 60u * 1000u;
  HYDRO_CHECK_EQ(static_cast<int>(manager.applyNetworkReference(network, sync_ms)),
                 static_cast<int>(TimeStatus::kOk));
  HYDRO_CHECK(manager.isReliable());
  HYDRO_CHECK(manager.isSuspect());
  HYDRO_CHECK(manager.isNetworkFallback());
  HYDRO_CHECK_EQ(manager.networkFallbackRemainingMs(sync_ms), hydro::time::kNetworkFallbackMs);

  // Даже ответ после окончания старого окна снова даёт полный резерв.
  const uint32_t late_sync_ms = sync_ms + hydro::time::kNetworkFallbackMs + 1000u;
  HYDRO_CHECK_EQ(static_cast<int>(manager.applyNetworkReference(network, late_sync_ms)),
                 static_cast<int>(TimeStatus::kOk));
  HYDRO_CHECK(manager.isReliable());
  HYDRO_CHECK(manager.isNetworkFallback());
  HYDRO_CHECK_EQ(manager.networkFallbackRemainingMs(late_sync_ms), hydro::time::kNetworkFallbackMs);

  // Только ответ RTC снимает fallback и suspect.
  clock.fail_read = false;
  clock.value = network;
  manager.refresh(late_sync_ms + 1000u);
  HYDRO_CHECK(!manager.isSuspect());
  HYDRO_CHECK(!manager.isNetworkFallback());
}

/// @brief Любое удачное чтение сбрасывает карантин: следующие 30 минут заново.
HYDRO_TEST(TimeManagerSource, recoveredClock_restartsGrace) {
  FakeClock clock;
  TimeManager manager(&clock);
  manager.refresh(0);

  clock.fail_read = true;
  manager.refresh(1000);
  HYDRO_CHECK(manager.isSuspect());

  // Часы ответили — карантин снят.
  clock.fail_read = false;
  manager.refresh(2000);
  HYDRO_CHECK(!manager.isSuspect());
  HYDRO_CHECK(manager.isReliable());

  // Новый сбой начинает отсчёт заново, а не продолжает прежнее окно.
  clock.fail_read = true;
  manager.refresh(3000);
  HYDRO_CHECK(manager.isSuspect());
  manager.refresh(3000u + hydro::time::kClockGraceMs - 1u);
  HYDRO_CHECK(manager.isReliable());
}

/// @brief Пока источник молчит, часы продолжают идти по millis().
HYDRO_TEST(TimeManagerSource, silentClock_stillAdvances) {
  FakeClock clock;
  clock.value = {2026, 11, 21, 18, 0, 0};
  TimeManager manager(&clock);
  manager.refresh(0);
  HYDRO_CHECK(manager.current().second == 0);

  clock.fail_read = true;
  manager.refresh(65000);  // прошло 65 секунд
  HYDRO_CHECK_EQ(manager.current().minute, 1);
  HYDRO_CHECK_EQ(manager.current().second, 5);
}

/// @brief Источник можно задать позже.
HYDRO_TEST(TimeManagerSource, setSourceLate_enablesRefresh) {
  TimeManager manager(nullptr);
  manager.refresh(0);
  HYDRO_CHECK(!manager.isReliable());

  FakeClock clock;
  manager.setSource(&clock);
  HYDRO_CHECK_EQ(static_cast<int>(manager.refresh(0)), static_cast<int>(TimeStatus::kOk));
  HYDRO_CHECK(manager.isReliable());
}

/// @brief Эталонное время применяется и записывается в RTC.
HYDRO_TEST(TimeManagerReference, validReference_writtenToRtc) {
  FakeClock clock;
  TimeManager manager(&clock);

  const DateTime reference = {2026, 11, 20, 14, 5, 0};
  HYDRO_CHECK_EQ(static_cast<int>(manager.applyReference(reference)),
                 static_cast<int>(TimeStatus::kOk));
  HYDRO_CHECK(manager.isReliable());
  HYDRO_CHECK_EQ(compare(manager.current(), reference), 0);
  HYDRO_CHECK_EQ(clock.write_count, 1);
  HYDRO_CHECK_EQ(compare(clock.value, reference), 0);
  HYDRO_CHECK_EQ(manager.referenceCount(), 1u);
}

/// @brief Недопустимое эталонное время не применяется.
HYDRO_TEST(TimeManagerReference, invalidReference_rejected) {
  FakeClock clock;
  TimeManager manager(&clock);
  manager.refresh(0);
  const DateTime before = manager.current();

  HYDRO_CHECK_EQ(static_cast<int>(manager.applyReference(DateTime{2000, 1, 1, 0, 0, 0})),
                 static_cast<int>(TimeStatus::kInvalidTime));
  HYDRO_CHECK_EQ(compare(manager.current(), before), 0);
  HYDRO_CHECK_EQ(clock.write_count, 0);
}

/// @brief Отказ записи в RTC не делает принятое время недостоверным.
HYDRO_TEST(TimeManagerReference, rtcWriteFailure_keepsTimeReliable) {
  FakeClock clock;
  clock.fail_write = true;
  TimeManager manager(&clock);

  const DateTime reference = {2026, 11, 20, 14, 5, 0};
  const TimeStatus status = manager.applyReference(reference);
  HYDRO_CHECK_EQ(static_cast<int>(status), static_cast<int>(TimeStatus::kRtcWriteFailed));
  HYDRO_CHECK(manager.isReliable());
  HYDRO_CHECK_EQ(compare(manager.current(), reference), 0);
  HYDRO_CHECK_EQ(manager.rtcWriteFailureCount(), 1u);
}

/// @brief Ручная установка равна применению эталона.
HYDRO_TEST(TimeManagerReference, setManual_appliesTime) {
  FakeClock clock;
  TimeManager manager(&clock);

  const DateTime manual = {2026, 12, 1, 8, 0, 0};
  HYDRO_CHECK_EQ(static_cast<int>(manager.setManual(manual)), static_cast<int>(TimeStatus::kOk));
  HYDRO_CHECK(manager.isReliable());
  HYDRO_CHECK_EQ(compare(manager.current(), manual), 0);
}

/// @brief Местное время учитывает смещение пояса.
HYDRO_TEST(TimeManagerReference, localTime_appliesUtcOffset) {
  FakeClock clock;
  TimeManager manager(&clock);
  manager.setUtcOffsetMinutes(240);  // UTC+4

  manager.applyReference(DateTime{2026, 11, 20, 12, 0, 0});
  const DateTime local = manager.localTime();
  HYDRO_CHECK_EQ(local.hour, 16);
  HYDRO_CHECK_EQ(local.minute, 0);
}

/// @brief Правдоподобная, но неверная дата RTC не перебивает принятое время.
///
/// @details На плате DS1307 отдал 2026-04-21 вместо 2026-11-21: поля допустимы,
/// и без проверки шага эта дата уезжала в журнал и в расчёт стадии.
HYDRO_TEST(TimeManagerSource, implausibleStep_isRejected) {
  FakeClock clock;
  clock.value = {2026, 11, 21, 18, 50, 17};
  TimeManager manager(&clock);
  HYDRO_CHECK_EQ(static_cast<int>(manager.refresh(0)), static_cast<int>(TimeStatus::kOk));

  // Мусорное, но допустимое по полям чтение: прыжок на семь месяцев назад.
  clock.value = {2026, 4, 21, 18, 50, 30};
  HYDRO_CHECK_EQ(static_cast<int>(manager.refresh(0)), static_cast<int>(TimeStatus::kInvalidTime));
  HYDRO_CHECK_EQ(manager.current().month, 11);
  HYDRO_CHECK_EQ(manager.current().day, 21);
}

/// @brief Небольшой ход часов не считается скачком.
HYDRO_TEST(TimeManagerSource, smallStep_isAccepted) {
  FakeClock clock;
  clock.value = {2026, 11, 21, 18, 50, 17};
  TimeManager manager(&clock);
  manager.refresh(0);

  clock.value = {2026, 11, 21, 18, 50, 47};  // прошло 30 секунд
  HYDRO_CHECK_EQ(static_cast<int>(manager.refresh(0)), static_cast<int>(TimeStatus::kOk));
  HYDRO_CHECK_EQ(manager.current().second, 47);
}

/// @brief Отрицательное смещение пояса сдвигает время назад.
HYDRO_TEST(TimeManagerReference, localTime_negativeOffset) {
  FakeClock clock;
  TimeManager manager(&clock);
  manager.setUtcOffsetMinutes(-300);  // UTC-5

  manager.applyReference(DateTime{2026, 11, 20, 3, 0, 0});
  const DateTime local = manager.localTime();
  HYDRO_CHECK_EQ(local.hour, 22);
  HYDRO_CHECK_EQ(local.day, 19);
}

/// @brief После записи эталона RTC отдаёт то же время.
HYDRO_TEST(TimeManagerReference, referenceSurvivesRefresh) {
  FakeClock clock;
  TimeManager manager(&clock);

  const DateTime reference = {2026, 11, 20, 14, 5, 0};
  manager.applyReference(reference);
  HYDRO_CHECK_EQ(static_cast<int>(manager.refresh(0)), static_cast<int>(TimeStatus::kOk));
  HYDRO_CHECK_EQ(compare(manager.current(), reference), 0);
}

/// @brief Источник и последнее эталонное время доступны наружу для монитора.
HYDRO_TEST(TimeManagerSource, monitorValues_reflectSourceAndReference) {
  FakeClock clock;
  clock.value = {2026, 11, 20, 9, 15, 30};
  TimeManager manager(&clock);
  HYDRO_CHECK(!manager.hasRtcValue());
  HYDRO_CHECK(!manager.hasReference());

  manager.refresh(0);
  HYDRO_CHECK(manager.hasRtcValue());
  HYDRO_CHECK_EQ(compare(manager.rtcValue(), clock.value), 0);

  const DateTime net = {2026, 11, 20, 9, 15, 36};
  HYDRO_CHECK_EQ(static_cast<int>(manager.applyReference(net)), static_cast<int>(TimeStatus::kOk));
  HYDRO_CHECK(manager.hasReference());
  HYDRO_CHECK_EQ(compare(manager.referenceValue(), net), 0);
  HYDRO_CHECK_EQ(manager.referenceDeltaSeconds(), 6);
  HYDRO_CHECK_EQ(manager.referenceCount(), 1u);
}

/// @brief Недостоверное чтение RTC тоже сохраняется: это диагностика.
HYDRO_TEST(TimeManagerSource, invalidRtcValue_keptForDiagnostics) {
  FakeClock clock;
  clock.value = {2000, 1, 1, 0, 0, 0};
  TimeManager manager(&clock);
  manager.refresh(0);
  HYDRO_CHECK(manager.hasRtcValue());
  HYDRO_CHECK(!isValid(manager.rtcValue()));
}

/// @brief Без чтения RTC расхождение не выдумывается.
HYDRO_TEST(TimeManagerSource, referenceWithoutRtc_deltaIsZero) {
  FakeClock clock;
  clock.fail_read = true;
  TimeManager manager(&clock);
  manager.refresh(0);
  manager.applyReference({2026, 11, 20, 9, 15, 36});
  HYDRO_CHECK(manager.hasReference());
  HYDRO_CHECK_EQ(manager.referenceDeltaSeconds(), 0);
}

/// @brief Расхождение через полночь считается по датам, а не как разница секунд.
HYDRO_TEST(TimeManagerSource, referenceAcrossMidnight_deltaIsPositive) {
  FakeClock clock;
  clock.value = {2026, 11, 20, 23, 59, 58};
  TimeManager manager(&clock);
  manager.refresh(0);
  manager.applyReference({2026, 11, 21, 0, 0, 2});
  HYDRO_CHECK_EQ(manager.referenceDeltaSeconds(), 4);
}

/// @brief Большая историческая коррекция не переносится в текущее отклонение.
HYDRO_TEST(TimeManagerSource, largeReferenceCorrection_doesNotLookCurrent) {
  FakeClock clock;
  clock.value = {2024, 1, 1, 0, 0, 0};
  TimeManager manager(&clock);

  manager.refresh(0);
  manager.applyReference({2026, 11, 23, 20, 0, 0});

  HYDRO_CHECK(manager.referenceDeltaSeconds() > 80000000);
  HYDRO_CHECK_EQ(manager.currentDeltaSeconds(), 0);
}

/// @brief Время, прошедшее после NTP, не считается уходом RTC.
HYDRO_TEST(TimeManagerSource, elapsedAfterReference_isNotCurrentDrift) {
  FakeClock clock;
  TimeManager manager(&clock);
  const DateTime reference = {2026, 11, 23, 20, 0, 0};

  manager.applyNetworkReference(reference, 0);
  clock.value = {2026, 11, 23, 20, 1, 0};
  HYDRO_CHECK_EQ(static_cast<int>(manager.refresh(60000)), static_cast<int>(TimeStatus::kOk));
  HYDRO_CHECK_EQ(manager.currentDeltaSeconds(), 0);
}

/// @brief Небольшой уход RTC сохраняется как текущее отклонение.
HYDRO_TEST(TimeManagerSource, rtcDrift_afterReference_isReported) {
  FakeClock clock;
  TimeManager manager(&clock);
  const DateTime reference = {2026, 11, 23, 20, 0, 0};

  manager.applyNetworkReference(reference, 0);
  clock.value = {2026, 11, 23, 20, 0, 2};
  HYDRO_CHECK_EQ(static_cast<int>(manager.refresh(1000)), static_cast<int>(TimeStatus::kOk));
  HYDRO_CHECK_EQ(manager.currentDeltaSeconds(), 1);
}

/// @brief Одиночный мусорный набор полей перечитывается, время остаётся достоверным.
HYDRO_TEST(TimeManagerSource, singleGlitch_isReadAgainAndIgnored) {
  FakeClock clock;
  clock.glitch_reads = 1;
  TimeManager manager(&clock);

  HYDRO_CHECK_EQ(static_cast<int>(manager.refresh(0)), static_cast<int>(TimeStatus::kOk));
  HYDRO_CHECK(manager.isReliable());
  HYDRO_CHECK_EQ(clock.read_count, 2);
  HYDRO_CHECK_EQ(compare(manager.rtcValue(), clock.value), 0);
}

/// @brief Два мусорных чтения подряд — недостоверность настоящая.
HYDRO_TEST(TimeManagerSource, doubleGlitch_staysUnreliable) {
  FakeClock clock;
  clock.glitch_reads = 2;
  TimeManager manager(&clock);

  HYDRO_CHECK_EQ(static_cast<int>(manager.refresh(0)), static_cast<int>(TimeStatus::kInvalidTime));
  HYDRO_CHECK(!manager.isReliable());
  HYDRO_CHECK_EQ(clock.read_count, 2);
}

}  // namespace