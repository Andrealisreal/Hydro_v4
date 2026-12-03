#include "hydro/safety/float_debounce.hpp"

namespace hydro {
namespace safety {

FloatDebounce::FloatDebounce() noexcept
    : _stable(false), _candidate(false), _pending(false), _since_ms(0) {}

void FloatDebounce::reset(bool state) noexcept {
  _stable = state;
  _candidate = state;
  _pending = false;
  _since_ms = 0;
}

bool FloatDebounce::feed(bool raw_active, uint32_t now_ms) noexcept {
  if (raw_active == _stable) {
    // Сигнал вернулся к действующему состоянию: незавершённое изменение
    // отменяется целиком. Дребезг и короткие помехи до защёлки не доходят.
    _pending = false;
    return _stable;
  }
  if (!_pending || _candidate != raw_active) {
    // Начало нового изменения либо смена направления: отсчёт заново.
    _pending = true;
    _candidate = raw_active;
    _since_ms = now_ms;
    return _stable;
  }
  // Разность беззнаковая: переполнение millis() не влияет на результат.
  if (static_cast<uint32_t>(now_ms - _since_ms) >= kStableMs) {
    _stable = _candidate;
    _pending = false;
  }
  return _stable;
}

}  // namespace safety
}  // namespace hydro
