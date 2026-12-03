#include "hydro/sensors/i2c_devices.hpp"

namespace hydro {
namespace sensors {

const char* deviceName(I2cRole role) noexcept {
  for (uint8_t i = 0; i < kI2cDeviceCount; ++i) {
    if (kI2cDevices[i].role == role) {
      return kI2cDevices[i].name;
    }
  }
  return "unknown";
}

bool isCritical(I2cRole role) noexcept {
  for (uint8_t i = 0; i < kI2cDeviceCount; ++i) {
    if (kI2cDevices[i].role == role) {
      return kI2cDevices[i].critical;
    }
  }
  return false;
}

uint8_t findDeviceIndex(uint8_t address) noexcept {
  for (uint8_t i = 0; i < kI2cDeviceCount; ++i) {
    if (kI2cDevices[i].address == address) {
      return i;
    }
  }
  return kI2cDeviceCount;
}

I2cPollResult makePollResult(uint8_t present_mask) noexcept {
  I2cPollResult result = {};
  result.present_mask = present_mask;
  for (uint8_t i = 0; i < kI2cDeviceCount; ++i) {
    const bool present = (present_mask & (1u << i)) != 0;
    result.states[i] = present ? DeviceState::kOk : DeviceState::kMissing;
  }
  return result;
}

bool hasCriticalFailure(const I2cPollResult& result) noexcept {
  for (uint8_t i = 0; i < kI2cDeviceCount; ++i) {
    if (kI2cDevices[i].critical && result.states[i] == DeviceState::kMissing) {
      return true;
    }
  }
  return false;
}

}  // namespace sensors
}  // namespace hydro