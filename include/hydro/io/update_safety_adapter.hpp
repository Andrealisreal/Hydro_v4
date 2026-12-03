#pragma once

#include "hydro/relays/relay_controller.hpp"
#include "hydro/safety/safety_logic.hpp"
#include "hydro/service/service_mode.hpp"
#include "hydro/update/update_session.hpp"

namespace hydro {
namespace io {

/// @brief Read-only safety view used by the local update session.
class UpdateSafetyAdapter final : public update::UpdateSafety {
public:
  UpdateSafetyAdapter(const safety::SafetyLogic& safety, const service::ServiceMode& service,
                      const relays::RelayController& relays) noexcept
      : _safety(safety), _service(service), _relays(relays) {}

  [[nodiscard]] bool lowLevelLatched() const noexcept override {
    return _safety.verdict().low_level_latched;
  }

  [[nodiscard]] bool loadsAreSafe() const noexcept override {
    const relays::LoadDemand& applied = _relays.applied();
    return applied.heater == relays::LoadState::kOff && applied.pump_pwm == 0;
  }

  [[nodiscard]] bool serviceModeActive() const noexcept override { return _service.active(); }

private:
  const safety::SafetyLogic& _safety;
  const service::ServiceMode& _service;
  const relays::RelayController& _relays;
};

}  // namespace io
}  // namespace hydro