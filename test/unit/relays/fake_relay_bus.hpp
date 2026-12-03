#pragma once

#include <cstdint>

#include "hydro/io/relay_bus.hpp"
#include "hydro/relays/loads.hpp"

namespace hydro {
namespace test {

/// @brief Подставная шина реле для host-тестов.
///
/// @details Хранит записанные уровни по каждому модулю отдельно: номера каналов
/// у разных модулей совпадают, поэтому общий массив исказил бы проверки.
/// Умеет отказывать в инициализации и записи, чтобы проверить обработку отказов.
class FakeRelayBus : public io::RelayBus {
public:
  FakeRelayBus() {
    for (uint8_t m = 0; m < relays::kRelayModuleCount; ++m) {
      present[m] = true;
      ready[m] = false;
      for (uint8_t ch = 0; ch < kChannels; ++ch) {
        levels[m][ch] = false;
        pwm[m][ch] = 0;
      }
    }
    freq = 0;
    freq_calls = 0;
    digital_writes = 0;
    write_fail = false;
    read_fail = false;
  }

  /// @brief Уровень канала модуля (для проверок в тестах).
  bool& level(relays::RelayModule module, uint8_t channel) {
    return levels[relays::moduleIndex(module)][channel];
  }

  /// @brief Уровень ШИМ канала модуля (для проверок в тестах).
  uint16_t& pwmLevel(relays::RelayModule module, uint8_t channel) {
    return pwm[relays::moduleIndex(module)][channel];
  }

  bool initModule(relays::RelayModule module) override {
    const uint8_t index = relays::moduleIndex(module);
    ready[index] = present[index];
    return ready[index];
  }

  bool writeDigital(relays::RelayModule module, uint8_t channel, bool high) override {
    if (!ready[relays::moduleIndex(module)] || write_fail) {
      return false;
    }
    levels[relays::moduleIndex(module)][channel] = high;
    ++digital_writes;
    return true;
  }

  bool readDigital(relays::RelayModule module, uint8_t channel, bool& high) override {
    if (!ready[relays::moduleIndex(module)] || read_fail) {
      return false;
    }
    high = levels[relays::moduleIndex(module)][channel];
    return true;
  }

  bool writePwm(relays::RelayModule module, uint8_t channel, uint16_t level) override {
    if (!ready[relays::moduleIndex(module)] || write_fail) {
      return false;
    }
    pwm[relays::moduleIndex(module)][channel] = level;
    return true;
  }

  bool readPwm(relays::RelayModule module, uint8_t channel, uint16_t& level) override {
    if (!ready[relays::moduleIndex(module)] || read_fail) {
      return false;
    }
    level = pwm[relays::moduleIndex(module)][channel];
    return true;
  }

  bool setPwmFrequency(relays::RelayModule module, uint16_t hz) override {
    if (!ready[relays::moduleIndex(module)]) {
      return false;
    }
    freq = hz;
    ++freq_calls;
    return true;
  }

  /// @brief Сколько каналов хранится на модуль (номера 1…4 плюс пустой нулевой).
  static constexpr uint8_t kChannels = 5;

  /// @brief Установленная частота ШИМ.
  uint16_t freq;
  /// @brief Сколько раз задавалась частота.
  uint8_t freq_calls;
  /// @brief Число цифровых записей (для проверки «пишем только изменения»).
  uint16_t digital_writes;
  /// @brief Модули, отвечающие на шине.
  bool present[relays::kRelayModuleCount];
  /// @brief Модули, прошедшие инициализацию.
  bool ready[relays::kRelayModuleCount];
  /// @brief Имитация отказа записи.
  bool write_fail;
  /// @brief Имитация отказа чтения.
  bool read_fail;

private:
  bool levels[relays::kRelayModuleCount][kChannels];
  uint16_t pwm[relays::kRelayModuleCount][kChannels];
};

}  // namespace test
}  // namespace hydro
