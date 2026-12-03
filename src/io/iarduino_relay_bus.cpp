#include "hydro/io/iarduino_relay_bus.hpp"

#include <Arduino.h>
#include <Wire.h>

namespace hydro {
namespace io {

IarduinoRelayBus::IarduinoRelayBus() noexcept
    : _light(relays::moduleAddress(relays::RelayModule::kLight)),
      _heater_compressor(relays::moduleAddress(relays::RelayModule::kHeaterCompressor)),
      _fan_pump(relays::moduleAddress(relays::RelayModule::kFanPump)) {
  for (uint8_t i = 0; i < relays::kRelayModuleCount; ++i) {
    _ready[i] = false;
  }
}

iarduino_I2C_Relay* IarduinoRelayBus::moduleFor(relays::RelayModule module) noexcept {
  switch (module) {
    case relays::RelayModule::kLight:
      return &_light;
    case relays::RelayModule::kHeaterCompressor:
      return &_heater_compressor;
    case relays::RelayModule::kFanPump:
      return &_fan_pump;
  }
  return nullptr;
}

bool IarduinoRelayBus::isReady(relays::RelayModule module) const noexcept {
  const uint8_t index = relays::moduleIndex(module);
  return index < relays::kRelayModuleCount && _ready[index];
}

bool IarduinoRelayBus::initModule(relays::RelayModule module) {
  iarduino_I2C_Relay* driver = moduleFor(module);
  if (driver == nullptr) {
    return false;
  }
  const bool ok = driver->begin(&Wire);
  _ready[relays::moduleIndex(module)] = ok;
  return ok;
}

bool IarduinoRelayBus::writeDigital(relays::RelayModule module, uint8_t channel, bool high) {
  if (!isReady(module)) {
    return false;
  }
  moduleFor(module)->digitalWrite(channel, high ? HIGH : LOW);
  return true;
}

bool IarduinoRelayBus::readDigital(relays::RelayModule module, uint8_t channel, bool& high) {
  if (!isReady(module)) {
    return false;
  }
  high = moduleFor(module)->digitalRead(channel) == HIGH;
  return true;
}

bool IarduinoRelayBus::writePwm(relays::RelayModule module, uint8_t channel, uint16_t level) {
  if (!isReady(module)) {
    return false;
  }
  const uint16_t clamped = level > relays::kMaxPwmLevel ? relays::kMaxPwmLevel : level;
  moduleFor(module)->analogWrite(channel, clamped);
  return true;
}

bool IarduinoRelayBus::readPwm(relays::RelayModule module, uint8_t channel, uint16_t& level) {
  if (!isReady(module)) {
    return false;
  }
  level = moduleFor(module)->analogRead(channel);
  return true;
}

bool IarduinoRelayBus::setPwmFrequency(relays::RelayModule module, uint16_t hz) {
  if (!isReady(module)) {
    return false;
  }
  // Библиотека молча игнорирует частоту вне 1…11999 Гц, поэтому значение
  // приводится к диапазону до вызова.
  moduleFor(module)->freqPWM(relays::clampPwmFrequency(hz));
  return true;
}

}  // namespace io
}  // namespace hydro
