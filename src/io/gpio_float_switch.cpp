#include "hydro/io/gpio_float_switch.hpp"

#include <Arduino.h>

#include "hydro/io/line_wiring_probe.hpp"

namespace hydro {
namespace io {

GpioFloatSwitch::GpioFloatSwitch() noexcept : _min_active_high(false), _max_active_high(false) {}

void GpioFloatSwitch::begin(settings::FloatPolarity min_polarity,
                            settings::FloatPolarity max_polarity) {
  // Подтяжка обязательна: без неё разомкнутый контакт «висит в воздухе» и
  // читается случайно, что для аварийного входа недопустимо.
  pinMode(kPinMin, INPUT_PULLUP);
  pinMode(kPinMax, INPUT_PULLUP);
  setPolarity(min_polarity, max_polarity);
}

void GpioFloatSwitch::setPolarity(settings::FloatPolarity min_polarity,
                                  settings::FloatPolarity max_polarity) noexcept {
  _min_active_high = min_polarity == settings::FloatPolarity::kActiveHigh;
  _max_active_high = max_polarity == settings::FloatPolarity::kActiveHigh;
}

safety::FloatReading GpioFloatSwitch::readLevelMin() const noexcept {
  return readPin(kPinMin, _min_active_high);
}

safety::FloatReading GpioFloatSwitch::readLevelMax() const noexcept {
  return readPin(kPinMax, _max_active_high);
}

bool GpioFloatSwitch::rawLevelHighMin() const noexcept {
  return digitalRead(kPinMin) == HIGH;
}

bool GpioFloatSwitch::rawLevelHighMax() const noexcept {
  return digitalRead(kPinMax) == HIGH;
}

sensors::LineWiring GpioFloatSwitch::wiringMin() const noexcept {
  const sensors::LineWiring wiring = measureLineWiring(kPinMin);
  // Поплавок читается с подтяжкой: измерение оставляет пин без неё, поэтому
  // возвращаем обязательный режим входа.
  pinMode(kPinMin, INPUT_PULLUP);
  return wiring;
}

sensors::LineWiring GpioFloatSwitch::wiringMax() const noexcept {
  const sensors::LineWiring wiring = measureLineWiring(kPinMax);
  pinMode(kPinMax, INPUT_PULLUP);
  return wiring;
}

safety::FloatReading GpioFloatSwitch::readPin(uint8_t pin, bool active_high) const noexcept {
  const bool high = digitalRead(pin) == HIGH;
  return safety::isFloatActive(high, active_high) ? safety::FloatReading::kActive
                                                  : safety::FloatReading::kInactive;
}

}  // namespace io
}  // namespace hydro
