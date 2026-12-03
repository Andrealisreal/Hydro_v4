#include "hydro/io/i2c_bus_probe.hpp"

#include <Wire.h>

namespace hydro {
namespace io {

void I2cBusProbe::begin() {
  Wire.begin();
}

bool I2cBusProbe::probeAddress(uint8_t address) noexcept {
  Wire.beginTransmission(address);
  // Нулевой код возврата означает, что устройство подтвердило запрос (ACK).
  // Данные не передаются: транзакция нужна только для проверки присутствия.
  return Wire.endTransmission() == 0;
}

uint8_t I2cBusProbe::probeAll() const noexcept {
  uint8_t mask = 0;
  for (uint8_t i = 0; i < sensors::kI2cDeviceCount; ++i) {
    if (probeAddress(sensors::kI2cDevices[i].address)) {
      mask = static_cast<uint8_t>(mask | (1u << i));
    }
  }
  return mask;
}

}  // namespace io
}  // namespace hydro