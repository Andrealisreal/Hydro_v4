#include "hydro/io/line_wiring_probe.hpp"

#include <Arduino.h>

namespace hydro {
namespace io {

sensors::LineWiring measureLineWiring(uint8_t pin) noexcept {
  // 1. Разряд: пин на мгновение выход, линия прижата к нулю.
  pinMode(pin, OUTPUT);
  digitalWrite(pin, LOW);
  delayMicroseconds(kLineWiringSettleUs);

  // 2. Отпустить и прочитать без всякой подтяжки: поднимет только внешняя цепь.
  pinMode(pin, INPUT);
  delayMicroseconds(kLineWiringSettleUs);
  const bool plain_high = digitalRead(pin) != 0;

  // 3. Прочитать со слабой внутренней подтяжкой: поднимет только она.
  pinMode(pin, INPUT_PULLUP);
  delayMicroseconds(kLineWiringSettleUs);
  const bool pullup_high = digitalRead(pin) != 0;

  // OneWire и поплавки рассчитывают на вход: подтяжку снимаем.
  pinMode(pin, INPUT);
  return sensors::classifyWiring(plain_high, pullup_high);
}

}  // namespace io
}  // namespace hydro