#pragma once

#include <Wire.h>
#include <cstdint>

#include "hydro/sensors/water_quality.hpp"

#include <iarduino_I2C_TDS.h>
#include <iarduino_I2C_pH.h>

namespace hydro {
namespace io {

/// @brief Адаптер модулей pH 0x11 и TDS/EC 0x12.
///
/// @details Адаптер не управляет нагрузками и не обращается к вебу. Он
/// периодически читает показания и состояние калибровки, а команды калибровки
/// принимает только из управляющего цикла.
class IarduinoWaterQualitySensor final {
public:
  static constexpr uint8_t kPhAddress = 0x11;
  static constexpr uint8_t kTdsAddress = 0x12;
  static constexpr uint32_t kPollMs = 5000;
  static constexpr float kPpmScale500 = 500.0f;

  IarduinoWaterQualitySensor() noexcept;

  /// @brief Инициализировать оба модуля.
  /// @return true, если хотя бы один модуль ответил.
  bool begin();

  /// @brief Выполнить один опрос по расписанию.
  /// @param now_ms Текущее значение `millis()`.
  /// @param temperature_c10 Температура жидкости, десятые доли °C.
  /// @param temperature_valid Признак достоверной температуры.
  void update(uint32_t now_ms, int16_t temperature_c10, bool temperature_valid);

  /// @brief Запустить этап калибровки.
  /// @param channel Модуль pH или TDS.
  /// @param stage Номер этапа: 1 или 2.
  /// @param value Известное значение раствора: pH либо ppm.
  /// @return false, если команда отвергнута модулем или параметры неверны.
  bool startCalibration(sensors::WaterQualityChannel channel, uint8_t stage, uint16_t value);

  /// @brief Текущий снимок показаний и диагностики.
  [[nodiscard]] const sensors::WaterQualitySnapshot& snapshot() const noexcept { return _snapshot; }

private:
  void readPh();
  void readTds(int16_t temperature_c10, bool temperature_valid);
  void updateCalibration();
  void resetSnapshot() noexcept;

  iarduino_I2C_pH _ph;
  iarduino_I2C_TDS _tds;
  sensors::WaterQualitySnapshot _snapshot;
  uint32_t _last_poll_ms;
  bool _ph_calibration_active;
  bool _tds_calibration_active;
};

}  // namespace io
}  // namespace hydro