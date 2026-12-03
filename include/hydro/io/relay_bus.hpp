#pragma once

#include <cstdint>

#include "hydro/relays/loads.hpp"

namespace hydro {
namespace io {

/// @brief Доступ к релейным модулям на шине I²C.
///
/// @details Чистая логика (`hydro::relays::RelayController`) работает только
/// через этот интерфейс, поэтому проверяется host-тестами с подставной шиной.
/// Реальная реализация — `IarduinoRelayBus`.
///
/// Каналы нумеруются 1…4, как в библиотеке `iarduino_I2C_Relay`.
class RelayBus {
public:
  virtual ~RelayBus() {}

  /// @brief Проверить модуль на шине и подготовить его к работе.
  /// @return true, если модуль ответил.
  virtual bool initModule(relays::RelayModule module) = 0;

  /// @brief Установить уровень на канале.
  /// @param channel Номер канала, 1…4.
  /// @param high true — высокий уровень (реле включено).
  /// @return true, если модуль инициализирован и команда отправлена.
  ///
  /// @details Библиотека модуля не подтверждает запись, поэтому true означает
  /// «команда отправлена исправному модулю», а не «реле переключилось».
  /// Фактическое состояние проверяется методом readDigital().
  virtual bool writeDigital(relays::RelayModule module, uint8_t channel, bool high) = 0;

  /// @brief Прочитать фактический уровень канала.
  /// @return true, если чтение выполнено.
  virtual bool readDigital(relays::RelayModule module, uint8_t channel, bool& high) = 0;

  /// @brief Установить уровень ШИМ на канале.
  /// @param level Уровень 0…relays::kMaxPwmLevel.
  virtual bool writePwm(relays::RelayModule module, uint8_t channel, uint16_t level) = 0;

  /// @brief Прочитать установленный уровень ШИМ.
  virtual bool readPwm(relays::RelayModule module, uint8_t channel, uint16_t& level) = 0;

  /// @brief Задать частоту ШИМ модуля.
  /// @param hz Частота; приводится к допустимому диапазону.
  virtual bool setPwmFrequency(relays::RelayModule module, uint16_t hz) = 0;
};

}  // namespace io
}  // namespace hydro
