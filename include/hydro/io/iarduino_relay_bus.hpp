#pragma once

#include <cstdint>

#include "hydro/io/relay_bus.hpp"
#include "hydro/relays/loads.hpp"

#include <iarduino_I2C_Relay.h>

namespace hydro {
namespace io {

/// @brief Шина реле на библиотеке `iarduino_I2C_Relay`.
///
/// @details Три модуля на фиксированных адресах (AGENTS.md §9.2). Модуль
/// считается доступным после успешного `begin()`; до этого команды не
/// отправляются, чтобы не занимать шину бессмысленными транзакциями.
class IarduinoRelayBus : public RelayBus {
public:
  IarduinoRelayBus() noexcept;

  bool initModule(relays::RelayModule module) override;
  bool writeDigital(relays::RelayModule module, uint8_t channel, bool high) override;
  bool readDigital(relays::RelayModule module, uint8_t channel, bool& high) override;
  bool writePwm(relays::RelayModule module, uint8_t channel, uint16_t level) override;
  bool readPwm(relays::RelayModule module, uint8_t channel, uint16_t& level) override;
  bool setPwmFrequency(relays::RelayModule module, uint16_t hz) override;

private:
  [[nodiscard]] iarduino_I2C_Relay* moduleFor(relays::RelayModule module) noexcept;
  [[nodiscard]] bool isReady(relays::RelayModule module) const noexcept;

  iarduino_I2C_Relay _light;
  iarduino_I2C_Relay _heater_compressor;
  iarduino_I2C_Relay _fan_pump;
  bool _ready[relays::kRelayModuleCount];
};

}  // namespace io
}  // namespace hydro
