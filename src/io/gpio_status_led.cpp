#include "hydro/io/gpio_status_led.hpp"

#include <Arduino.h>

namespace hydro {
namespace io {

void GpioStatusLed::begin() noexcept {
  pinMode(kPin, OUTPUT);
  digitalWrite(kPin, LOW);
  _on = false;
}

void GpioStatusLed::set(bool on) noexcept {
  if (on == _on) {
    return;
  }
  _on = on;
  digitalWrite(kPin, on ? HIGH : LOW);
}

}  // namespace io
}  // namespace hydro