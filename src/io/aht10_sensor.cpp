#include "hydro/io/aht10_sensor.hpp"

#include <cmath>

namespace hydro {
namespace io {

Aht10Sensor::Aht10Sensor() noexcept
    : _sensor(kAddress, AHT1x_SENSOR), _logic(), _schedule(kPollMs), _present(false) {}

bool Aht10Sensor::begin() {
  _present = _sensor.begin(kSdaPin, kSclPin, 100000, 1000);
  _schedule = sensors::PollSchedule(kPollMs);
  return _present;
}

void Aht10Sensor::update(uint32_t now_ms) {
  if (!_schedule.isDue(now_ms)) {
    return;
  }

  _schedule.markPolled(now_ms);
  if (!_present && !_sensor.begin(kSdaPin, kSclPin, 100000, 1000)) {
    _logic.update(sensors::ClimateStatus::kDisconnected, 0.0f, 0.0f, now_ms);
    return;
  }
  _present = true;

  const float humidity = _sensor.readHumidity(true);
  const float temperature = _sensor.readTemperature(false);
  if (!std::isfinite(humidity) || !std::isfinite(temperature) || humidity >= 255.0f ||
      temperature >= 255.0f) {
    _logic.update(sensors::ClimateStatus::kDisconnected, 0.0f, 0.0f, now_ms);
    _present = false;
    return;
  }
  _logic.update(sensors::ClimateStatus::kOk, temperature, humidity, now_ms);
}

}  // namespace io
}  // namespace hydro