#pragma once

#include <cstdint>

#include "hydro/sensors/i2c_devices.hpp"
#include "hydro/sensors/sensor_interfaces.hpp"

namespace hydro {
namespace io {

/// @brief Опрос ожидаемых устройств на шине I²C.
///
/// @details Проверяются только адреса из таблицы AGENTS.md §9.2: полное
/// сканирование диапазона не нужно и удлиняет опрос. Каждый адрес
/// проверяется короткой транзакцией без записи данных.
class I2cBusProbe : public sensors::DeviceProbe {
public:
  /// @brief Инициализировать шину.
  void begin();

  /// @brief Опросить все ожидаемые устройства.
  /// @return Маска ответивших устройств (бит i — kI2cDevices[i]).
  [[nodiscard]] uint8_t probeAll() const noexcept override;

  /// @brief Проверить одно устройство по адресу.
  /// @return true, если устройство ответило.
  [[nodiscard]] static bool probeAddress(uint8_t address) noexcept;
};

}  // namespace io
}  // namespace hydro