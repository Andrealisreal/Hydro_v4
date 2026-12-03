#include "hydro/sensors/i2c_devices.hpp"

#include "test_framework.h"

namespace {

using hydro::sensors::DeviceState;
using hydro::sensors::hasCriticalFailure;
using hydro::sensors::I2cPollResult;
using hydro::sensors::I2cRole;
using hydro::sensors::isCritical;
using hydro::sensors::kI2cDeviceCount;
using hydro::sensors::makePollResult;

/// @brief Все устройства ответили.
HYDRO_TEST(I2cDevices, allPresent_noFailure) {
  const I2cPollResult result = makePollResult(0x3F);
  for (uint8_t i = 0; i < kI2cDeviceCount; ++i) {
    HYDRO_CHECK_EQ(static_cast<int>(result.states[i]), static_cast<int>(DeviceState::kOk));
  }
  HYDRO_CHECK(!hasCriticalFailure(result));
}

/// @brief Потеря модуля нагревателя критична.
HYDRO_TEST(I2cDevices, heaterModuleMissing_isCritical) {
  const I2cPollResult result = makePollResult(0x3F & ~(1u << 1));  // без 0x09
  HYDRO_CHECK(hasCriticalFailure(result));
}

/// @brief Потеря модуля вентиляторов и насоса критична.
HYDRO_TEST(I2cDevices, pumpModuleMissing_isCritical) {
  const I2cPollResult result = makePollResult(0x3F & ~(1u << 2));  // без 0x10
  HYDRO_CHECK(hasCriticalFailure(result));
}

/// @brief Потеря света и RTC не блокирует нагрузки.
HYDRO_TEST(I2cDevices, lightAndRtcMissing_notCritical) {
  const I2cPollResult result = makePollResult(0x3F & ~(1u << 0) & ~(1u << 3));
  HYDRO_CHECK(!hasCriticalFailure(result));
}

/// @brief Пустая шина критична: оба модуля нагрузок отсутствуют.
HYDRO_TEST(I2cDevices, emptyBus_isCritical) {
  const I2cPollResult result = makePollResult(0x00);
  HYDRO_CHECK(hasCriticalFailure(result));
}

/// @brief Критичность ролей соответствует AGENTS.md §9.3.6.
HYDRO_TEST(I2cDevices, criticalRoles_matchSpec) {
  HYDRO_CHECK(isCritical(I2cRole::kHeaterPump));
  HYDRO_CHECK(isCritical(I2cRole::kFanPump));
  HYDRO_CHECK(!isCritical(I2cRole::kLight));
  HYDRO_CHECK(!isCritical(I2cRole::kRtc));
  HYDRO_CHECK(!isCritical(I2cRole::kPh));
  HYDRO_CHECK(!isCritical(I2cRole::kTds));
}

/// @brief Адреса соответствуют AGENTS.md §9.2.
HYDRO_TEST(I2cDevices, addresses_matchSpec) {
  HYDRO_CHECK_EQ(hydro::sensors::kI2cDevices[0].address, 0x08);
  HYDRO_CHECK_EQ(hydro::sensors::kI2cDevices[1].address, 0x09);
  HYDRO_CHECK_EQ(hydro::sensors::kI2cDevices[2].address, 0x10);
  HYDRO_CHECK_EQ(hydro::sensors::kI2cDevices[3].address, 0x68);
  HYDRO_CHECK_EQ(hydro::sensors::kI2cDevices[4].address, 0x11);
  HYDRO_CHECK_EQ(hydro::sensors::kI2cDevices[5].address, 0x12);
}

/// @brief Поиск устройства по адресу.
HYDRO_TEST(I2cDevices, findDeviceIndex_knownAddresses) {
  HYDRO_CHECK_EQ(hydro::sensors::findDeviceIndex(0x08), 0);
  HYDRO_CHECK_EQ(hydro::sensors::findDeviceIndex(0x68), 3);
  HYDRO_CHECK_EQ(hydro::sensors::findDeviceIndex(0x11), 4);
  HYDRO_CHECK_EQ(hydro::sensors::findDeviceIndex(0x12), 5);
  HYDRO_CHECK_EQ(hydro::sensors::findDeviceIndex(0x13), kI2cDeviceCount);
}

/// @brief Имена устройств пригодны для журнала.
HYDRO_TEST(I2cDevices, deviceNames_areNotEmpty) {
  HYDRO_CHECK(hydro::sensors::deviceName(I2cRole::kLight)[0] != '\0');
  HYDRO_CHECK(hydro::sensors::deviceName(I2cRole::kRtc)[0] != '\0');
}

}  // namespace