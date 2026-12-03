#include "hydro/service/status_led.hpp"

namespace hydro {
namespace led {
namespace {

/// @brief Одна фаза узора: сколько горит и сколько не горит.
struct Step {
  uint16_t on_ms;
  uint16_t off_ms;
};

/// @brief Узор — последовательность фаз, повторяющаяся по кругу.
struct Pattern {
  const Step* steps;
  uint8_t count;
};

// Норма: ровный свет. Фаза «не горит» нулевая, поэтому светодиод горит всегда.
const Step kNormalSteps[] = {{1000, 0}};
// Защёлка: частая вспышка, чтобы аварию было видно издалека.
const Step kLowLevelSteps[] = {{100, 100}};
// Потеря модуля нагрузок: двойная вспышка с длинной паузой.
const Step kCriticalI2cSteps[] = {{120, 120}, {120, 1200}};
// Нет сети: редкая вспышка. Установка работает, но веб недоступен.
const Step kWifiLostSteps[] = {{150, 1850}};
// Перелив: три короткие вспышки. Информационно, не авария.
const Step kOverflowSteps[] = {{120, 120}, {120, 120}, {120, 1500}};

/// @brief Таблица узоров по состояниям; индекс — значение LedState.
const Pattern kPatterns[] = {
    {kNormalSteps, 1},       // kNormal
    {kLowLevelSteps, 1},     // kLowLevelAlarm
    {kCriticalI2cSteps, 2},  // kCriticalI2c
    {kWifiLostSteps, 1},     // kWifiLost
    {kOverflowSteps, 3},     // kOverflow
};

constexpr uint8_t kPatternCount = sizeof(kPatterns) / sizeof(kPatterns[0]);

const Pattern& patternFor(LedState state) noexcept {
  const uint8_t index = static_cast<uint8_t>(state);
  if (index >= kPatternCount) {
    return kPatterns[0];
  }
  return kPatterns[index];
}

}  // namespace

LedState selectState(bool low_level_latched, bool critical_i2c, bool wifi_connected,
                     bool overflow) noexcept {
  if (low_level_latched) {
    return LedState::kLowLevelAlarm;
  }
  if (critical_i2c) {
    return LedState::kCriticalI2c;
  }
  if (!wifi_connected) {
    return LedState::kWifiLost;
  }
  if (overflow) {
    return LedState::kOverflow;
  }
  return LedState::kNormal;
}

StatusLed::StatusLed() noexcept : _state(LedState::kNormal), _start_ms(0), _initialized(false) {}

bool StatusLed::update(uint32_t now_ms, LedState state) noexcept {
  if (!_initialized || state != _state) {
    _state = state;
    _start_ms = now_ms;
    _initialized = true;
  }

  const Pattern& pattern = patternFor(_state);
  uint32_t period = 0;
  for (uint8_t index = 0; index < pattern.count; ++index) {
    period += pattern.steps[index].on_ms + pattern.steps[index].off_ms;
  }
  if (period == 0) {
    return false;
  }

  // Положение внутри периода считается от millis(), поэтому мигание не
  // накапливает дрейф и не зависит от периода цикла управления.
  uint32_t position = static_cast<uint32_t>(now_ms - _start_ms) % period;
  for (uint8_t index = 0; index < pattern.count; ++index) {
    if (position < pattern.steps[index].on_ms) {
      return true;
    }
    position -= pattern.steps[index].on_ms;
    if (position < pattern.steps[index].off_ms) {
      return false;
    }
    position -= pattern.steps[index].off_ms;
  }
  return false;
}

}  // namespace led
}  // namespace hydro