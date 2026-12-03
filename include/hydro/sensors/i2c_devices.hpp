#pragma once

#include <cstdint>

namespace hydro {
namespace sensors {

/// @brief Роль устройства на шине I²C.
enum class I2cRole : uint8_t {
  kLight = 0,       ///< Модуль 0x08: два канала освещения.
  kHeaterPump = 1,  ///< Модуль 0x09: нагреватель (K1) и компрессор (K2, НЗ).
  kFanPump = 2,     ///< Модуль 0x10: вентиляторы (K1) и насос (K2, ШИМ).
  kRtc = 3,         ///< DS1307 0x68: часы реального времени.
  kPh = 4,          ///< Модуль pH 0x11.
  kTds = 5,         ///< Модуль TDS/EC 0x12.
};

/// @brief Описание ожидаемого устройства на шине.
struct I2cDeviceSpec {
  uint8_t address;   ///< Адрес на шине.
  I2cRole role;      ///< Роль в установке.
  bool critical;     ///< Потеря требует безопасного состояния нагрузок.
  const char* name;  ///< Имя для журнала.
};

/// @brief Число ожидаемых устройств.
constexpr uint8_t kI2cDeviceCount = 6;

/// @brief Таблица ожидаемых устройств (AGENTS.md §9.2).
///
/// @details Адреса менять нельзя. Критичными считаются модули нагрузок 0x09 и
/// 0x10: при потере связи нагрузки переводятся в безопасное состояние
/// (AGENTS.md §9.3.6). Свет и RTC не критичны для безопасности.
constexpr I2cDeviceSpec kI2cDevices[kI2cDeviceCount] = {
    {0x08, I2cRole::kLight, false, "light"},     {0x09, I2cRole::kHeaterPump, true, "heater_pump"},
    {0x10, I2cRole::kFanPump, true, "fan_pump"}, {0x68, I2cRole::kRtc, false, "rtc"},
    {0x11, I2cRole::kPh, false, "ph"},           {0x12, I2cRole::kTds, false, "tds"},
};

/// @brief Состояние одного устройства.
enum class DeviceState : uint8_t {
  kOk = 0,   ///< Отвечает на шине.
  kMissing,  ///< Не отвечает.
};

/// @brief Итог опроса шины.
struct I2cPollResult {
  DeviceState states[kI2cDeviceCount];  ///< Состояние каждого устройства.
  uint8_t present_mask;                 ///< Битовая маска ответивших устройств.
};

/// @brief Текстовое имя устройства по роли.
[[nodiscard]] const char* deviceName(I2cRole role) noexcept;

/// @brief Признак критичности устройства для безопасности.
[[nodiscard]] bool isCritical(I2cRole role) noexcept;

/// @brief Найти индекс устройства по адресу.
/// @return Индекс 0…kI2cDeviceCount−1 либо kI2cDeviceCount, если адрес не наш.
[[nodiscard]] uint8_t findDeviceIndex(uint8_t address) noexcept;

/// @brief Потеряно ли хотя бы одно критичное устройство.
/// @param result Итог опроса.
/// @return true, если критичный модуль не отвечает.
[[nodiscard]] bool hasCriticalFailure(const I2cPollResult& result) noexcept;

/// @brief Собрать итог опроса по маске ответивших устройств.
/// @param present_mask Битовая маска: бит i выставлен, если kI2cDevices[i] ответил.
[[nodiscard]] I2cPollResult makePollResult(uint8_t present_mask) noexcept;

}  // namespace sensors
}  // namespace hydro