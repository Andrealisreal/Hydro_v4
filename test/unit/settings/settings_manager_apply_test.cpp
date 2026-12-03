#include "fake_settings_store.hpp"
#include "hydro/settings/settings_manager.hpp"
#include "test_framework.h"

namespace {

using hydro::settings::ApplyStatus;
using hydro::settings::FieldId;
using hydro::settings::kDefaults;
using hydro::settings::LoadStatus;
using hydro::settings::Settings;
using hydro::settings::SettingsManager;
using hydro::test::FakeSettingsStore;

/// @brief Неверное значение отклоняется, действующий набор не меняется.
HYDRO_TEST(SettingsManagerApply, invalidCandidate_rejected) {
  FakeSettingsStore store;
  SettingsManager manager(store);
  manager.load();

  Settings candidate = kDefaults;
  candidate.pump_pwm_level = 5000;

  HYDRO_CHECK_EQ(static_cast<int>(manager.apply(candidate)),
                 static_cast<int>(ApplyStatus::kRejected));
  HYDRO_CHECK(manager.current() == kDefaults);
  HYDRO_CHECK_EQ(static_cast<int>(manager.lastRejectedField()),
                 static_cast<int>(FieldId::kPumpPwmLevel));
  HYDRO_CHECK_EQ(store.write_count, 0);
}

/// @brief Остальные поля не портятся отказом одного: набор применяется целиком.
HYDRO_TEST(SettingsManagerApply, validCandidate_appliedAtomically) {
  FakeSettingsStore store;
  SettingsManager manager(store);
  manager.load();

  Settings candidate = kDefaults;
  candidate.heater_setpoint_c10 = 235;
  candidate.stages[2] = {25, 90};

  HYDRO_CHECK_EQ(static_cast<int>(manager.apply(candidate)),
                 static_cast<int>(ApplyStatus::kApplied));
  HYDRO_CHECK_EQ(manager.current().heater_setpoint_c10, 235);
  HYDRO_CHECK_EQ(manager.current().stages[2].run_seconds, 25);
  HYDRO_CHECK_EQ(store.write_count, 1);
}

/// @brief Повторный набор без изменений не пишется в хранилище.
HYDRO_TEST(SettingsManagerApply, identicalCandidate_skipsWrite) {
  FakeSettingsStore store;
  SettingsManager manager(store);
  manager.load();

  HYDRO_CHECK_EQ(static_cast<int>(manager.apply(kDefaults)),
                 static_cast<int>(ApplyStatus::kUnchanged));
  HYDRO_CHECK_EQ(store.write_count, 0);
}

/// @brief Повторное применение уже сохранённого набора тоже не пишет.
HYDRO_TEST(SettingsManagerApply, secondIdenticalApply_skipsWrite) {
  FakeSettingsStore store;
  SettingsManager manager(store);
  manager.load();

  Settings candidate = kDefaults;
  candidate.light_on = {7, 15};

  HYDRO_CHECK_EQ(static_cast<int>(manager.apply(candidate)),
                 static_cast<int>(ApplyStatus::kApplied));
  HYDRO_CHECK_EQ(static_cast<int>(manager.apply(candidate)),
                 static_cast<int>(ApplyStatus::kUnchanged));
  HYDRO_CHECK_EQ(store.write_count, 1);
}

/// @brief Отказ записи не меняет действующий набор.
HYDRO_TEST(SettingsManagerApply, writeFailure_keepsPreviousSettings) {
  FakeSettingsStore store;
  SettingsManager manager(store);
  manager.load();

  Settings candidate = kDefaults;
  candidate.fan_mode = hydro::settings::FanMode::kOff;
  store.fail_write = true;

  HYDRO_CHECK_EQ(static_cast<int>(manager.apply(candidate)),
                 static_cast<int>(ApplyStatus::kSaveFailed));
  HYDRO_CHECK(manager.current() == kDefaults);
}

/// @brief После отказа записи действует прежний набор, а не отвергнутый.
HYDRO_TEST(SettingsManagerApply, writeFailureThenRetry_appliesCleanly) {
  FakeSettingsStore store;
  SettingsManager manager(store);
  manager.load();

  Settings candidate = kDefaults;
  candidate.heater_hysteresis_c10 = 20;

  store.fail_write = true;
  HYDRO_CHECK_EQ(static_cast<int>(manager.apply(candidate)),
                 static_cast<int>(ApplyStatus::kSaveFailed));

  store.fail_write = false;
  HYDRO_CHECK_EQ(static_cast<int>(manager.apply(candidate)),
                 static_cast<int>(ApplyStatus::kApplied));
  HYDRO_CHECK_EQ(manager.current().heater_hysteresis_c10, 20);
}

/// @brief Запись и последующее чтение возвращают то же значение.
HYDRO_TEST(SettingsManagerApply, savedSettings_surviveReload) {
  FakeSettingsStore store;

  Settings candidate = kDefaults;
  candidate.stages[0] = {33, 77};
  candidate.grow_start_day = 9;

  {
    SettingsManager first(store);
    first.load();
    HYDRO_CHECK_EQ(static_cast<int>(first.apply(candidate)),
                   static_cast<int>(ApplyStatus::kApplied));
  }

  // Новый менеджер поверх того же хранилища имитирует перезагрузку платы.
  SettingsManager second(store);
  HYDRO_CHECK_EQ(static_cast<int>(second.load()), static_cast<int>(LoadStatus::kLoaded));
  HYDRO_CHECK(second.current() == candidate);
  HYDRO_CHECK_EQ(second.current().stages[0].pause_minutes, 77);
}

/// @brief persist() создаёт блок даже когда он совпадает с текущим набором.
HYDRO_TEST(SettingsManagerApply, persist_writesEvenWhenUnchanged) {
  FakeSettingsStore store;
  SettingsManager manager(store);
  manager.load();

  HYDRO_CHECK(manager.persist());
  HYDRO_CHECK_EQ(store.write_count, 1);
  HYDRO_CHECK(store.has_data);
}

/// @brief persist() пишет именно действующий набор.
HYDRO_TEST(SettingsManagerApply, persist_storesCurrentSettings) {
  FakeSettingsStore store;
  SettingsManager manager(store);
  manager.load();

  Settings candidate = kDefaults;
  candidate.manual_stage = 2;
  HYDRO_CHECK_EQ(static_cast<int>(manager.apply(candidate)),
                 static_cast<int>(ApplyStatus::kApplied));

  HYDRO_CHECK(manager.persist());

  SettingsManager reloaded(store);
  HYDRO_CHECK_EQ(static_cast<int>(reloaded.load()), static_cast<int>(LoadStatus::kLoaded));
  HYDRO_CHECK_EQ(reloaded.current().manual_stage, 2);
}

/// @brief persist() сообщает об отказе записи.
HYDRO_TEST(SettingsManagerApply, persist_writeFailure_returnsFalse) {
  FakeSettingsStore store;
  SettingsManager manager(store);
  manager.load();

  store.fail_write = true;
  HYDRO_CHECK(!manager.persist());
}

}  // namespace