#include "hydro/relays/loads.hpp"

namespace hydro {
namespace relays {

LoadDemand safeDemand() noexcept {
  LoadDemand demand;
  demand.light = LoadState::kOff;
  demand.heater = LoadState::kOff;
  demand.compressor = LoadState::kOn;
  demand.fans = LoadState::kOff;
  demand.pump_pwm = 0;
  return demand;
}

bool isConsistent(const LoadDemand& demand) noexcept {
  return demand.pump_pwm <= kMaxPwmLevel;
}

bool channelLevelIsHigh(LoadState state, ContactType contact) noexcept {
  const bool on = state == LoadState::kOn;
  if (contact == ContactType::kNormallyClosed) {
    return !on;
  }
  return on;
}

uint16_t clampPwmFrequency(uint16_t hz) noexcept {
  if (hz < kMinPwmFreqHz) {
    return kMinPwmFreqHz;
  }
  if (hz > kMaxPwmFreqHz) {
    return kMaxPwmFreqHz;
  }
  return hz;
}

uint8_t moduleIndex(RelayModule module) noexcept {
  return static_cast<uint8_t>(module);
}

uint8_t moduleAddress(RelayModule module) noexcept {
  switch (module) {
    case RelayModule::kLight:
      return 0x08;
    case RelayModule::kHeaterCompressor:
      return 0x09;
    case RelayModule::kFanPump:
      return 0x10;
  }
  return 0;
}

}  // namespace relays
}  // namespace hydro
