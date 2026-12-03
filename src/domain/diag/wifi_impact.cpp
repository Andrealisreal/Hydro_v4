#include "hydro/diag/wifi_impact.hpp"

namespace hydro {
namespace diag {

// 3 минуты с радио, 7 минут без, и так дважды: 20 минут на весь опыт.
// Окна без радио длиннее, потому что именно в них ожидается эффект, а окна с
// радио короткие — они нужны только как контроль.
const WifiImpactPhase kWifiImpactPhases[kWifiImpactPhaseCount] = {
    {true, 3u * 60u * 1000u},
    {false, 7u * 60u * 1000u},
    {true, 3u * 60u * 1000u},
    {false, 7u * 60u * 1000u},
};

void WifiImpactPlan::begin(uint32_t now_ms) noexcept {
  _index = 0;
  _started_ms = now_ms;
  _finished = false;
  _begun = true;
}

WifiImpactStep WifiImpactPlan::update(uint32_t now_ms) noexcept {
  WifiImpactStep step{WifiImpactAction::kNone, 0};
  if (!_begun || _finished) {
    return step;
  }
  const uint32_t elapsed = static_cast<uint32_t>(now_ms - _started_ms);
  if (elapsed < kWifiImpactPhases[_index].duration_ms) {
    return step;
  }

  // Окно закончилось: сообщаем его номер и переходим к следующему. За проход
  // выполняется не больше одного перехода, а новое окно начинается с текущего
  // момента: при задержке цикла расписание удлиняется, но ни одно окно не
  // пропускается — иначе опыт мог бы перескочить окно «без Wi-Fi».
  step.finished_phase = _index;
  ++_index;
  _started_ms = now_ms;
  if (_index >= kWifiImpactPhaseCount) {
    _finished = true;
    step.action = WifiImpactAction::kFinished;
    return step;
  }
  step.action = kWifiImpactPhases[_index].wifi_on ? WifiImpactAction::kResumeWifi
                                                  : WifiImpactAction::kSuspendWifi;
  return step;
}

bool WifiImpactPlan::isWifiOn() const noexcept {
  if (!_begun || _finished) {
    return true;
  }
  return kWifiImpactPhases[_index].wifi_on;
}

uint32_t WifiImpactPlan::remainingMs(uint32_t now_ms) const noexcept {
  if (!_begun || _finished) {
    return 0;
  }
  const uint32_t elapsed = static_cast<uint32_t>(now_ms - _started_ms);
  const uint32_t duration = kWifiImpactPhases[_index].duration_ms;
  return elapsed >= duration ? 0 : duration - elapsed;
}

int16_t hitRatePerMille(uint32_t reads, uint32_t hits) noexcept {
  if (reads == 0) {
    return 0;
  }
  // 64 бита только здесь: произведение hits*1000 на больших окнах вышло бы за
  // uint32. Функция вызывается раз в несколько минут, скорость не важна.
  const uint64_t clamped = hits > reads ? reads : hits;
  const uint64_t per_mille = (clamped * 1000u) / reads;
  return per_mille > 32767u ? static_cast<int16_t>(32767) : static_cast<int16_t>(per_mille);
}

}  // namespace diag
}  // namespace hydro
