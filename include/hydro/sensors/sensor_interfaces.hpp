#pragma once

#include <cstdint>

#include "hydro/sensors/temperature.hpp"

namespace hydro {
namespace sensors {

/// @brief Абстракция датчика температуры.
///
/// @details Логика опроса (SensorHub) работает через этот интерфейс, поэтому
/// проверяется host-тестами с подставным датчиком. Реальная реализация —
/// `hydro::io::Ds18b20Sensor`.
class TemperatureSensor {
public:
  virtual ~TemperatureSensor() {}

  /// @brief Запустить преобразование.
  /// @return false, если датчик отсутствует.
  virtual bool startConversion() = 0;

  /// @brief Готово ли преобразование.
  [[nodiscard]] virtual bool isConversionDone() const = 0;

  /// @brief Прочитать результат преобразования.
  /// @param out Температура в десятых долях градуса.
  /// @return Исход проверки значения.
  [[nodiscard]] virtual TempStatus readConversion(int16_t& out) = 0;
};

/// @brief Абстракция опроса шины I²C.
///
/// @details Реальная реализация — `hydro::io::I2cBusProbe`.
class DeviceProbe {
public:
  virtual ~DeviceProbe() {}

  /// @brief Опросить ожидаемые устройства.
  /// @return Маска ответивших устройств.
  [[nodiscard]] virtual uint8_t probeAll() const = 0;
};

}  // namespace sensors
}  // namespace hydro