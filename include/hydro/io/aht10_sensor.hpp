#pragma once

#include <AHTxx.h>
#include <cstdint>

#include "hydro/sensors/climate.hpp"
#include "hydro/sensors/poll_schedule.hpp"

namespace hydro {
namespace io {

/// @brief Адаптер AHT10 на стандартном I²C-адресе 0x38.
///
/// @details AHT10 — необязательный датчик климата. Его отказ не меняет
/// `critical_failure` и не влияет на насос или нагреватель. Опрос выполняется
/// не чаще паспортного интервала, чтобы не создавать саморазогрев датчика.
class Aht10Sensor final {
public:
  static constexpr uint8_t kAddress = sensors::kAht10Address;
  static constexpr uint8_t kSdaPin = sensors::kAht10SdaPin;
  static constexpr uint8_t kSclPin = sensors::kAht10SclPin;
  static constexpr uint32_t kPollMs = 10000;

  Aht10Sensor() noexcept;

  /// @brief Инициализировать датчик и шину I²C.
  /// @return true, если AHT10 ответил при инициализации.
  bool begin();

  /// @brief Выполнить один неблокирующий по расписанию опрос.
  /// @param now_ms Текущее `millis()`.
  void update(uint32_t now_ms);

  /// @brief Снимок последнего показания.
  [[nodiscard]] const sensors::ClimateSnapshot& snapshot() const noexcept {
    return _logic.snapshot();
  }

  /// @brief Присутствует ли датчик по результату последней инициализации/опроса.
  [[nodiscard]] bool present() const noexcept { return _present; }

private:
  AHTxx _sensor;
  sensors::ClimateLogic _logic;
  sensors::PollSchedule _schedule;
  bool _present;
};

}  // namespace io
}  // namespace hydro