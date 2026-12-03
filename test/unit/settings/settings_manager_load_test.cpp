#include "fake_settings_store.hpp"
#include "hydro/settings/settings_manager.hpp"
#include "test_framework.h"

namespace {

using hydro::settings::encode;
using hydro::settings::kBlobCapacity;
using hydro::settings::kDefaults;
using hydro::settings::LoadStatus;
using hydro::settings::Settings;
using hydro::settings::SettingsManager;
using hydro::test::FakeSettingsStore;

/// @brief Без сохранённого блока поднимаются значения по умолчанию.
HYDRO_TEST(SettingsManagerLoad, noData_fallsBackToDefaults) {
  FakeSettingsStore store;
  SettingsManager manager(store);

  HYDRO_CHECK_EQ(static_cast<int>(manager.load()), static_cast<int>(LoadStatus::kDefaultsNoData));
  HYDRO_CHECK(manager.current() == kDefaults);
}

/// @brief Сохранённый блок загружается как есть.
HYDRO_TEST(SettingsManagerLoad, validBlock_restored) {
  FakeSettingsStore store;
  Settings saved = kDefaults;
  saved.heater_setpoint_c10 = 245;
  saved.stages[1] = {12, 45};

  uint8_t buffer[kBlobCapacity] = {};
  const size_t length = encode(saved, buffer, sizeof(buffer));
  HYDRO_CHECK(length > 0);
  store.setBlob(buffer, length);

  SettingsManager manager(store);
  HYDRO_CHECK_EQ(static_cast<int>(manager.load()), static_cast<int>(LoadStatus::kLoaded));
  HYDRO_CHECK(manager.current() == saved);
  HYDRO_CHECK_EQ(manager.current().heater_setpoint_c10, 245);
}

/// @brief Ошибка чтения не оставляет установку без настроек.
HYDRO_TEST(SettingsManagerLoad, readError_fallsBackToDefaults) {
  FakeSettingsStore store;
  store.fail_read = true;
  SettingsManager manager(store);

  HYDRO_CHECK_EQ(static_cast<int>(manager.load()),
                 static_cast<int>(LoadStatus::kDefaultsReadError));
  HYDRO_CHECK(manager.current() == kDefaults);
}

/// @brief Повреждённый блок не роняет плату: поднимаются значения по умолчанию.
HYDRO_TEST(SettingsManagerLoad, corruptedBlock_fallsBackToDefaults) {
  FakeSettingsStore store;
  uint8_t buffer[kBlobCapacity] = {};
  const size_t length = encode(kDefaults, buffer, sizeof(buffer));
  buffer[10] = static_cast<uint8_t>(buffer[10] ^ 0x5Au);
  store.setBlob(buffer, length);

  SettingsManager manager(store);
  HYDRO_CHECK_EQ(static_cast<int>(manager.load()),
                 static_cast<int>(LoadStatus::kDefaultsCorrupted));
  HYDRO_CHECK(manager.current() == kDefaults);
}

/// @brief Блок с чужой версией схемы не применяется.
HYDRO_TEST(SettingsManagerLoad, unsupportedVersion_fallsBackToDefaults) {
  FakeSettingsStore store;
  uint8_t buffer[kBlobCapacity] = {};
  const size_t length = encode(kDefaults, buffer, sizeof(buffer));
  buffer[4] = 77;
  store.setBlob(buffer, length);

  SettingsManager manager(store);
  HYDRO_CHECK_EQ(static_cast<int>(manager.load()),
                 static_cast<int>(LoadStatus::kDefaultsUnsupportedVersion));
  HYDRO_CHECK(manager.current() == kDefaults);
}

/// @brief Целостный блок с недопустимыми значениями не применяется.
HYDRO_TEST(SettingsManagerLoad, outOfRangeBlock_fallsBackToDefaults) {
  FakeSettingsStore store;
  Settings broken = kDefaults;
  broken.heater_setpoint_c10 = 999;

  uint8_t buffer[kBlobCapacity] = {};
  const size_t length = encode(broken, buffer, sizeof(buffer));
  store.setBlob(buffer, length);

  SettingsManager manager(store);
  HYDRO_CHECK_EQ(static_cast<int>(manager.load()), static_cast<int>(LoadStatus::kDefaultsInvalid));
  HYDRO_CHECK(manager.current() == kDefaults);
}

/// @brief Загрузка не пишет в хранилище: дефолты сами по себе не сохраняются.
HYDRO_TEST(SettingsManagerLoad, loadDoesNotWrite) {
  FakeSettingsStore store;
  SettingsManager manager(store);
  manager.load();
  HYDRO_CHECK_EQ(store.write_count, 0);
}

}  // namespace