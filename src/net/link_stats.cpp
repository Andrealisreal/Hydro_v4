#include "hydro/net/link_stats.hpp"

namespace hydro {
namespace net {

LinkStats::LinkStats() noexcept
    : _connected(false),
      _ever_connected(false),
      _connect_count(0),
      _disconnect_count(0),
      _state_since_ms(0),
      _accumulated_connected_ms(0),
      _longest_outage_ms(0),
      _last_outage_ms(0) {}

void LinkStats::update(uint32_t now_ms, bool connected) noexcept {
  if (connected == _connected) {
    return;
  }

  const uint32_t elapsed = static_cast<uint32_t>(now_ms - _state_since_ms);

  if (connected) {
    // Вторая и последующие установки связи означают, что перед этим была
    // потеря: её длительность фиксируется как результат.
    if (_ever_connected) {
      _last_outage_ms = elapsed;
      if (elapsed > _longest_outage_ms) {
        _longest_outage_ms = elapsed;
      }
    }
    ++_connect_count;
    _ever_connected = true;
  } else {
    // Терять можно только то, что было установлено: первое состояние «нет
    // связи» — это старт, а не авария.
    if (_ever_connected) {
      ++_disconnect_count;
    }
    _accumulated_connected_ms += elapsed;
  }

  _connected = connected;
  _state_since_ms = now_ms;
}

uint32_t LinkStats::totalConnectedMs(uint32_t now_ms) const noexcept {
  if (!_connected) {
    return _accumulated_connected_ms;
  }
  return _accumulated_connected_ms + static_cast<uint32_t>(now_ms - _state_since_ms);
}

uint32_t LinkStats::currentOutageMs(uint32_t now_ms) const noexcept {
  if (_connected) {
    return 0;
  }
  return static_cast<uint32_t>(now_ms - _state_since_ms);
}

}  // namespace net
}  // namespace hydro