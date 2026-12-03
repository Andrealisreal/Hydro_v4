#include "hydro/relays/relay_controller.hpp"

namespace hydro {
namespace relays {

RelayController::RelayController(io::RelayBus& bus) noexcept
    : _bus(bus), _applied(safeDemand()), _pwm_freq_hz(kMaxPwmFreqHz), _last_failure_mask(0) {
  for (uint8_t i = 0; i < kRelayModuleCount; ++i) {
    _available[i] = false;
  }
}

bool RelayController::begin(uint16_t pwm_freq_hz) {
  for (uint8_t i = 0; i < kRelayModuleCount; ++i) {
    _available[i] = _bus.initModule(static_cast<RelayModule>(i));
  }

  // Частота задаётся до первой команды ШИМ: иначе модуль применит значение по
  // умолчанию (490 Гц), и первый пуск насоса пойдёт не на настроенной частоте.
  _pwm_freq_hz = clampPwmFrequency(pwm_freq_hz);
  const bool freq_ok = _bus.setPwmFrequency(RelayModule::kFanPump, _pwm_freq_hz);

  // Нагрузки переводятся в безопасное состояние до того, как заработает любая
  // логика управления (план §P4.4).
  const bool safe_ok = write(safeDemand(), true);
  return safe_ok && freq_ok;
}

bool RelayController::apply(const LoadDemand& demand) {
  if (!isConsistent(demand)) {
    _last_failure_mask = kFailureInconsistent;
    return false;
  }
  return write(demand, false);
}

bool RelayController::applySafe() {
  return apply(safeDemand());
}

bool RelayController::isModuleAvailable(RelayModule module) const noexcept {
  const uint8_t index = moduleIndex(module);
  return index < kRelayModuleCount && _available[index];
}

bool RelayController::write(const LoadDemand& demand, bool force) {
  // Все вызовы выполняются до объединения результатов: отказ одного канала не
  // должен оставлять остальные нагрузки в прежнем состоянии.
  _last_failure_mask = 0;
  const bool light_ok = applyLight(demand.light, force);
  const bool heater_ok = applyHeater(demand.heater, force);
  const bool compressor_ok = applyCompressor(demand.compressor, force);
  const bool fans_ok = applyFans(demand.fans, force);
  const bool pump_ok = applyPump(demand.pump_pwm, force);
  if (!light_ok) {
    _last_failure_mask |= kFailureLight;
  }
  if (!heater_ok) {
    _last_failure_mask |= kFailureHeater;
  }
  if (!compressor_ok) {
    _last_failure_mask |= kFailureCompressor;
  }
  if (!fans_ok) {
    _last_failure_mask |= kFailureFans;
  }
  if (!pump_ok) {
    _last_failure_mask |= kFailurePump;
  }
  return light_ok && heater_ok && compressor_ok && fans_ok && pump_ok;
}

bool RelayController::writeDigital(RelayModule module, uint8_t channel, bool high) {
  if (!isModuleAvailable(module)) {
    return false;
  }
  return _bus.writeDigital(module, channel, high);
}

bool RelayController::readDigital(RelayModule module, uint8_t channel, bool& high) const {
  if (!isModuleAvailable(module)) {
    return false;
  }
  return _bus.readDigital(module, channel, high);
}

bool RelayController::applyLight(LoadState state, bool force) {
  if (!force && state == _applied.light) {
    return true;
  }
  const bool high = channelLevelIsHigh(state, ContactType::kNormallyOpen);
  const bool a = writeDigital(RelayModule::kLight, kLightChannelA, high);
  const bool b = writeDigital(RelayModule::kLight, kLightChannelB, high);
  if (!a || !b) {
    return false;
  }
  _applied.light = state;
  return true;
}

bool RelayController::applyHeater(LoadState state, bool force) {
  if (!force && state == _applied.heater) {
    return true;
  }
  const bool high = channelLevelIsHigh(state, ContactType::kNormallyOpen);
  if (!writeDigital(RelayModule::kHeaterCompressor, kHeaterChannel, high)) {
    return false;
  }
  _applied.heater = state;
  return true;
}

bool RelayController::applyCompressor(LoadState state, bool force) {
  if (!force && state == _applied.compressor) {
    return true;
  }
  // Компрессор подключён через нормально-замкнутый контакт: «включён» требует
  // обесточенного реле. Значение команды не равно физическому состоянию.
  const bool high = channelLevelIsHigh(state, ContactType::kNormallyClosed);
  if (!writeDigital(RelayModule::kHeaterCompressor, kCompressorChannel, high)) {
    return false;
  }
  _applied.compressor = state;
  return true;
}

bool RelayController::applyFans(LoadState state, bool force) {
  if (!force && state == _applied.fans) {
    return true;
  }
  // Вентиляторы не используют ШИМ: только включение и выключение (план §3.4.3).
  const bool high = channelLevelIsHigh(state, ContactType::kNormallyOpen);
  if (!writeDigital(RelayModule::kFanPump, kFansChannel, high)) {
    return false;
  }
  _applied.fans = state;
  return true;
}

bool RelayController::applyPump(uint16_t level, bool force) {
  if (!force && level == _applied.pump_pwm) {
    return true;
  }
  if (level > kMaxPwmLevel) {
    return false;
  }
  if (!isModuleAvailable(RelayModule::kFanPump)) {
    return false;
  }
  if (!_bus.writePwm(RelayModule::kFanPump, kPumpChannel, level)) {
    return false;
  }
  _applied.pump_pwm = level;
  return true;
}

uint8_t RelayController::verify() const {
  uint8_t failures = 0;
  bool high = false;

  const bool light_expected = channelLevelIsHigh(_applied.light, ContactType::kNormallyOpen);
  if (!readDigital(RelayModule::kLight, kLightChannelA, high) || high != light_expected) {
    ++failures;
  }
  if (!readDigital(RelayModule::kLight, kLightChannelB, high) || high != light_expected) {
    ++failures;
  }

  const bool heater_expected = channelLevelIsHigh(_applied.heater, ContactType::kNormallyOpen);
  if (!readDigital(RelayModule::kHeaterCompressor, kHeaterChannel, high) ||
      high != heater_expected) {
    ++failures;
  }

  const bool compressor_expected =
      channelLevelIsHigh(_applied.compressor, ContactType::kNormallyClosed);
  if (!readDigital(RelayModule::kHeaterCompressor, kCompressorChannel, high) ||
      high != compressor_expected) {
    ++failures;
  }

  const bool fans_expected = channelLevelIsHigh(_applied.fans, ContactType::kNormallyOpen);
  if (!readDigital(RelayModule::kFanPump, kFansChannel, high) || high != fans_expected) {
    ++failures;
  }

  uint16_t level = 0;
  if (!isModuleAvailable(RelayModule::kFanPump) ||
      !_bus.readPwm(RelayModule::kFanPump, kPumpChannel, level) || level != _applied.pump_pwm) {
    ++failures;
  }

  return failures;
}

}  // namespace relays
}  // namespace hydro
