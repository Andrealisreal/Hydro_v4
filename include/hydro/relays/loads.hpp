#pragma once

#include <cstdint>

namespace hydro {
namespace relays {

/// @brief Логическое состояние нагрузки.
///
/// @details Именно состояние нагрузки, а не уровень на канале модуля: для
/// нормально-замкнутого контакта эти понятия противоположны (AGENTS.md §9.3.3).
enum class LoadState : uint8_t {
  kOff = 0,  ///< Нагрузка не работает.
  kOn = 1,   ///< Нагрузка работает.
};

/// @brief Тип контакта, через который подключена нагрузка.
enum class ContactType : uint8_t {
  kNormallyOpen = 0,    ///< Реле обесточено — нагрузка выключена.
  kNormallyClosed = 1,  ///< Реле обесточено — нагрузка включена.
};

/// @brief Модуль реле на шине I²C.
enum class RelayModule : uint8_t {
  kLight = 0,             ///< 0x08: два канала освещения.
  kHeaterCompressor = 1,  ///< 0x09: K1 нагреватель (НО), K2 компрессор (НЗ).
  kFanPump = 2,           ///< 0x10: K1 вентиляторы, K2 насос (ШИМ).
};

/// @brief Число модулей реле.
constexpr uint8_t kRelayModuleCount = 3;

/// @brief Максимальный уровень ШИМ модуля 0x10 (12 бит).
constexpr uint16_t kMaxPwmLevel = 4095;

/// @brief Наименьшая частота ШИМ, Гц.
constexpr uint16_t kMinPwmFreqHz = 1;

/// @brief Наибольшая частота ШИМ, которую принимает модуль 0x10, Гц.
///
/// @details Библиотека `iarduino_I2C_Relay` проверяет условие
/// `frequency < 12000` и молча игнорирует значение 12000 Гц. Поэтому предел
/// равен 11999 Гц: иначе настройка «максимальная частота» не применялась бы.
constexpr uint16_t kMaxPwmFreqHz = 11999;

/// @brief Номера каналов модулей (нумерация библиотеки: 1…4).
constexpr uint8_t kLightChannelA = 1;
constexpr uint8_t kLightChannelB = 2;
constexpr uint8_t kHeaterChannel = 1;
constexpr uint8_t kCompressorChannel = 2;
constexpr uint8_t kFansChannel = 1;
constexpr uint8_t kPumpChannel = 2;

/// @brief Требуемое состояние всех нагрузок.
///
/// @details Насос задаётся только уровнем ШИМ: при нулевой мощности полив
/// считается отключённым (план §3.1.9).
struct LoadDemand {
  LoadState light;       ///< Освещение (оба канала одновременно).
  LoadState heater;      ///< Нагреватель.
  LoadState compressor;  ///< Компрессор (физика определяется НЗ-контактом).
  LoadState fans;        ///< Вентиляторы.
  uint16_t pump_pwm;     ///< Уровень ШИМ насоса, 0…kMaxPwmLevel.
};

/// @brief Состояние, в которое нагрузки переводятся при отказе.
///
/// @details Насос и нагреватель выключены — это главное требование
/// безопасности. Компрессор оставлен включённым: аэрация безопасна, а при
/// потере питания модуля 0x09 НЗ-контакт всё равно замкнут, то есть команда
/// совпадает с физикой.
[[nodiscard]] LoadDemand safeDemand() noexcept;

/// @brief Проверить набор на внутреннюю согласованность.
/// @return false, если уровень ШИМ вне 0…kMaxPwmLevel.
[[nodiscard]] bool isConsistent(const LoadDemand& demand) noexcept;

/// @brief Уровень на канале модуля для заданного состояния нагрузки.
/// @param state Требуемое состояние нагрузки.
/// @param contact Тип контакта модуля.
/// @return true — высокий уровень (реле включено), false — низкий.
///
/// @details Для нормально-замкнутого контакта состояние «включено» требует
/// обесточенного реле, поэтому уровень инвертируется.
[[nodiscard]] bool channelLevelIsHigh(LoadState state, ContactType contact) noexcept;

/// @brief Привести частоту ШИМ к диапазону, который принимает модуль.
/// @param hz Запрошенная частота.
/// @return Частота в диапазоне kMinPwmFreqHz…kMaxPwmFreqHz.
[[nodiscard]] uint16_t clampPwmFrequency(uint16_t hz) noexcept;

/// @brief Индекс модуля в таблицах контроллера.
[[nodiscard]] uint8_t moduleIndex(RelayModule module) noexcept;

/// @brief Адрес модуля на шине I²C (AGENTS.md §9.2).
[[nodiscard]] uint8_t moduleAddress(RelayModule module) noexcept;

}  // namespace relays
}  // namespace hydro
