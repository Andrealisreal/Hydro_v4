#include "hydro/sensors/climate.hpp"

#include <cmath>

namespace hydro {
namespace sensors {
namespace {

constexpr float kMinTemperatureC = -40.0f;
constexpr float kMaxTemperatureC = 85.0f;
constexpr float kMinHumidityPercent = 0.0f;
constexpr float kMaxHumidityPercent = 100.0f;

int16_t toTemperatureC10(float value) noexcept {
  const float scaled = value * 10.0f;
  return static_cast<int16_t>(scaled >= 0.0f ? scaled + 0.5f : scaled - 0.5f);
}

uint16_t toHumidityCentiPercent(float value) noexcept {
  return static_cast<uint16_t>(value * 100.0f + 0.5f);
}

}  // namespace

ClimateStatus convertReading(float temperature_c, float humidity_percent,
                             ClimateSnapshot& out) noexcept {
  if (!std::isfinite(temperature_c) || !std::isfinite(humidity_percent) ||
      temperature_c < kMinTemperatureC || temperature_c > kMaxTemperatureC ||
      humidity_percent < kMinHumidityPercent || humidity_percent > kMaxHumidityPercent) {
    return ClimateStatus::kOutOfRange;
  }

  out.temperature_c10 = toTemperatureC10(temperature_c);
  out.humidity_centi_percent = toHumidityCentiPercent(humidity_percent);
  return ClimateStatus::kOk;
}

const char* toString(ClimateStatus status) noexcept {
  switch (status) {
    case ClimateStatus::kNoData:
      return "no_data";
    case ClimateStatus::kOk:
      return "ok";
    case ClimateStatus::kDisconnected:
      return "disconnected";
    case ClimateStatus::kOutOfRange:
      return "out_of_range";
  }
  return "unknown";
}

ClimateLogic::ClimateLogic() noexcept : _snapshot{}, _has_data(false), _suspect_since_ms(0) {
  _snapshot.status = ClimateStatus::kNoData;
}

void ClimateLogic::update(ClimateStatus status, float temperature_c, float humidity_percent,
                          uint32_t now_ms) noexcept {
  ++_snapshot.reads;
  if (status == ClimateStatus::kOk) {
    ClimateSnapshot reading = _snapshot;
    if (convertReading(temperature_c, humidity_percent, reading) != ClimateStatus::kOk) {
      status = ClimateStatus::kOutOfRange;
    } else {
      _snapshot.temperature_c10 = reading.temperature_c10;
      _snapshot.humidity_centi_percent = reading.humidity_centi_percent;
      ++_snapshot.updates;
      _snapshot.status = ClimateStatus::kOk;
      _snapshot.suspect = false;
      _snapshot.grace_remaining_ms = 0;
      _has_data = true;
      return;
    }
  }

  ++_snapshot.failures;
  if (!_has_data) {
    _snapshot.status = status;
    _snapshot.temperature_c10 = 0;
    _snapshot.humidity_centi_percent = 0;
    _snapshot.suspect = false;
    _snapshot.grace_remaining_ms = 0;
    return;
  }

  if (!_snapshot.suspect) {
    _snapshot.suspect = true;
    _suspect_since_ms = now_ms;
  }
  const uint32_t elapsed = static_cast<uint32_t>(now_ms - _suspect_since_ms);
  if (elapsed >= kGraceMs) {
    _snapshot.status = status;
    _snapshot.temperature_c10 = 0;
    _snapshot.humidity_centi_percent = 0;
    _snapshot.suspect = false;
    _snapshot.grace_remaining_ms = 0;
    _has_data = false;
    return;
  }

  _snapshot.status = ClimateStatus::kOk;
  _snapshot.grace_remaining_ms = kGraceMs - elapsed;
}

uint32_t ClimateLogic::graceRemainingMs(uint32_t now_ms) const noexcept {
  if (!_snapshot.suspect) {
    return 0;
  }
  const uint32_t elapsed = static_cast<uint32_t>(now_ms - _suspect_since_ms);
  return elapsed >= kGraceMs ? 0 : kGraceMs - elapsed;
}

}  // namespace sensors
}  // namespace hydro