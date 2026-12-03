#pragma once

#include <cstdint>

#include "hydro/sensors/sensor_interfaces.hpp"

namespace hydro {
namespace test {

/// @brief Подставной датчик температуры.
class FakeTemperatureSensor final : public sensors::TemperatureSensor {
public:
  bool present = true;           ///< Датчик отвечает.
  bool conversion_ready = true;  ///< Преобразование завершено.
  float celsius = 22.5f;         ///< Выдаваемое показание.
  int start_count = 0;           ///< Число запусков преобразования.
  int read_count = 0;            ///< Число чтений результата.

  bool startConversion() override {
    ++start_count;
    if (!present) {
      return false;
    }
    conversion_ready = false;  // готовность наступает через advance()
    return true;
  }

  [[nodiscard]] bool isConversionDone() const override { return conversion_ready; }

  [[nodiscard]] sensors::TempStatus readConversion(int16_t& out) override {
    ++read_count;
    return sensors::convertReading(celsius, out);
  }

  /// @brief Имитировать завершение преобразования.
  void advance() { conversion_ready = true; }
};

/// @brief Подставной опрос шины I²C.
class FakeDeviceProbe final : public sensors::DeviceProbe {
public:
  uint8_t mask = 0x0F;          ///< Маска ответивших устройств.
  mutable int probe_count = 0;  ///< Число опросов шины.

  [[nodiscard]] uint8_t probeAll() const override {
    ++probe_count;
    return mask;
  }
};

}  // namespace test
}  // namespace hydro