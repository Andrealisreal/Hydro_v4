#include "hydro/sensors/water_quality.hpp"

#include <cmath>

namespace hydro {
namespace sensors {

bool convertPh(float value, int16_t& out) noexcept {
  if (!std::isfinite(value) || value < 0.0f || value > 14.0f) {
    return false;
  }
  const float scaled = value * 1000.0f;
  if (scaled > 32767.0f) {
    return false;
  }
  out = static_cast<int16_t>(scaled + 0.5f);
  return true;
}

bool calculatePpm500(float ec_mscm, uint16_t& out) noexcept {
  if (!std::isfinite(ec_mscm) || ec_mscm < 0.0f) {
    return false;
  }
  const float ppm = ec_mscm * 500.0f;
  if (ppm > 65535.0f) {
    return false;
  }
  out = static_cast<uint16_t>(ppm + 0.5f);
  return true;
}

const char* toString(WaterQualityStatus status) noexcept {
  switch (status) {
    case WaterQualityStatus::kNoData:
      return "no_data";
    case WaterQualityStatus::kOk:
      return "ok";
    case WaterQualityStatus::kDisconnected:
      return "disconnected";
    case WaterQualityStatus::kOutOfRange:
      return "out_of_range";
  }
  return "unknown";
}

}  // namespace sensors
}  // namespace hydro