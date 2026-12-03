#include "hydro/service/service_mode.hpp"

namespace hydro {
namespace service {

Permission checkChannel(ServiceChannel channel, const safety::SafetyVerdict& verdict,
                        bool temperature_valid, uint16_t pump_pwm_level) noexcept {
  // Потеря модуля нагрузок переводит всё в безопасное состояние: ни один канал
  // в этом случае не включается (AGENTS.md §9.3.6).
  if (verdict.loads_safe_required) {
    return Permission{false, DenyReason::kCriticalI2c};
  }

  switch (channel) {
    case ServiceChannel::kPump:
      // Защёлка низкого уровня запрещает насос навсегда, до перезапуска
      // (AGENTS.md §9.3.1). Сервисный режим её не снимает.
      if (!verdict.pump_allowed) {
        return Permission{false, DenyReason::kLowLevelLatched};
      }
      if (pump_pwm_level == 0) {
        return Permission{false, DenyReason::kPumpDisabled};
      }
      return Permission{true, DenyReason::kNone};

    case ServiceChannel::kHeater:
      if (!verdict.pump_allowed) {
        return Permission{false, DenyReason::kLowLevelLatched};
      }
      // Нагреватель без достоверной температуры выключается всегда
      // (AGENTS.md §9.3.4), в том числе по команде оператора.
      if (!temperature_valid || !verdict.heater_allowed) {
        return Permission{false, DenyReason::kTemperatureInvalid};
      }
      return Permission{true, DenyReason::kNone};

    case ServiceChannel::kFans:
    case ServiceChannel::kLight:
    case ServiceChannel::kCompressor:
      // Эти нагрузки защёлка не блокирует: она запрещает только насос и
      // нагреватель (AGENTS.md §9.3.1).
      return Permission{true, DenyReason::kNone};

    case ServiceChannel::kCount:
      break;
  }
  return Permission{false, DenyReason::kCriticalI2c};
}

const char* channelName(ServiceChannel channel) noexcept {
  switch (channel) {
    case ServiceChannel::kFans:
      return "fans";
    case ServiceChannel::kPump:
      return "pump";
    case ServiceChannel::kLight:
      return "light";
    case ServiceChannel::kHeater:
      return "heater";
    case ServiceChannel::kCompressor:
      return "compressor";
    case ServiceChannel::kCount:
      break;
  }
  return "unknown";
}

Permission checkManualWatering(const safety::SafetyVerdict& verdict, bool window_open, bool hold,
                               bool service_active, bool pump_running, uint16_t pump_pwm_level,
                               uint16_t run_seconds) noexcept {
  if (verdict.loads_safe_required) {
    return Permission{false, DenyReason::kCriticalI2c};
  }
  if (!verdict.pump_allowed) {
    return Permission{false, DenyReason::kLowLevelLatched};
  }
  if (!verdict.watering_allowed) {
    return Permission{false, DenyReason::kTimeUnreliable};
  }
  if (!window_open) {
    return Permission{false, DenyReason::kWateringWindowClosed};
  }
  if (hold) {
    return Permission{false, DenyReason::kAutomationHold};
  }
  if (service_active) {
    return Permission{false, DenyReason::kServiceActive};
  }
  if (pump_running) {
    return Permission{false, DenyReason::kPumpAlreadyRunning};
  }
  if (pump_pwm_level == 0) {
    return Permission{false, DenyReason::kPumpDisabled};
  }
  if (run_seconds == 0) {
    return Permission{false, DenyReason::kStageRunDisabled};
  }
  return Permission{true, DenyReason::kNone};
}

const char* denyReasonToken(DenyReason reason) noexcept {
  switch (reason) {
    case DenyReason::kNone:
      return "none";
    case DenyReason::kLowLevelLatched:
      return "low_level_latched";
    case DenyReason::kCriticalI2c:
      return "critical_i2c";
    case DenyReason::kTemperatureInvalid:
      return "temperature_invalid";
    case DenyReason::kPumpDisabled:
      return "pump_disabled";
    case DenyReason::kTimeUnreliable:
      return "time_unreliable";
    case DenyReason::kWateringWindowClosed:
      return "watering_window_closed";
    case DenyReason::kAutomationHold:
      return "automation_hold";
    case DenyReason::kStageRunDisabled:
      return "stage_run_disabled";
    case DenyReason::kPumpAlreadyRunning:
      return "pump_already_running";
    case DenyReason::kServiceActive:
      return "service_active";
    case DenyReason::kNoManualWatering:
      return "no_manual_watering";
  }
  return "unknown";
}

const char* denyReasonText(DenyReason reason) noexcept {
  switch (reason) {
    case DenyReason::kNone:
      return "";
    case DenyReason::kLowLevelLatched:
      return "заблокировано: авария низкого уровня";
    case DenyReason::kCriticalI2c:
      return "заблокировано: потерян модуль нагрузок";
    case DenyReason::kTemperatureInvalid:
      return "заблокировано: температура недостоверна";
    case DenyReason::kPumpDisabled:
      return "заблокировано: нулевой ШИМ насоса в настройках";
    case DenyReason::kTimeUnreliable:
      return "заблокировано: время недостоверно";
    case DenyReason::kWateringWindowClosed:
      return "заблокировано: окно полива закрыто";
    case DenyReason::kAutomationHold:
      return "заблокировано: автоматика на удержании после старта или сбоя";
    case DenyReason::kStageRunDisabled:
      return "заблокировано: у текущей стадии нулевая длительность";
    case DenyReason::kPumpAlreadyRunning:
      return "заблокировано: насос уже работает";
    case DenyReason::kServiceActive:
      return "заблокировано: активен сервисный сеанс";
    case DenyReason::kNoManualWatering:
      return "разовый полив не выполняется";
  }
  return "";
}

ServiceMode::ServiceMode() noexcept : _active(false), _just_expired(false), _deadline_ms(0) {
  for (uint8_t index = 0; index < kServiceChannelCount; ++index) {
    _on[index] = false;
  }
}

void ServiceMode::begin(uint32_t now_ms) noexcept {
  _active = true;
  _just_expired = false;
  // Любая новая команда продлевает сеанс: оператор ещё у установки.
  _deadline_ms = now_ms + kServiceTimeoutMs;
}

void ServiceMode::exit() noexcept {
  _active = false;
  _just_expired = false;
  allOff();
}

void ServiceMode::setChannel(ServiceChannel channel, bool on) noexcept {
  if (channel >= ServiceChannel::kCount) {
    return;
  }
  _on[static_cast<uint8_t>(channel)] = on;
}

void ServiceMode::allOff() noexcept {
  for (uint8_t index = 0; index < kServiceChannelCount; ++index) {
    _on[index] = false;
  }
}

void ServiceMode::update(uint32_t now_ms) noexcept {
  _just_expired = false;
  if (!_active) {
    return;
  }
  if (static_cast<int32_t>(now_ms - _deadline_ms) >= 0) {
    // Сеанс истёк: нагрузки снимаются, управление возвращается автоматике.
    _active = false;
    _just_expired = true;
    allOff();
  }
}

bool ServiceMode::isOn(ServiceChannel channel) const noexcept {
  if (channel >= ServiceChannel::kCount) {
    return false;
  }
  return _on[static_cast<uint8_t>(channel)];
}

uint32_t ServiceMode::remainingMs(uint32_t now_ms) const noexcept {
  if (!_active) {
    return 0;
  }
  const int32_t left = static_cast<int32_t>(_deadline_ms - now_ms);
  return left > 0 ? static_cast<uint32_t>(left) : 0;
}

relays::LoadDemand ServiceMode::demand(uint16_t pump_pwm_level) const noexcept {
  relays::LoadDemand demand = relays::safeDemand();
  demand.fans = isOn(ServiceChannel::kFans) ? relays::LoadState::kOn : relays::LoadState::kOff;
  demand.light = isOn(ServiceChannel::kLight) ? relays::LoadState::kOn : relays::LoadState::kOff;
  demand.heater = isOn(ServiceChannel::kHeater) ? relays::LoadState::kOn : relays::LoadState::kOff;
  demand.compressor =
      isOn(ServiceChannel::kCompressor) ? relays::LoadState::kOn : relays::LoadState::kOff;
  demand.pump_pwm = isOn(ServiceChannel::kPump) ? pump_pwm_level : 0;
  return demand;
}

}  // namespace service
}  // namespace hydro