#pragma once

#include <cstdint>

#include "hydro/io/relay_bus.hpp"
#include "hydro/relays/loads.hpp"

namespace hydro {
namespace relays {

/// @brief Биты диагностики последней неудачной записи набора нагрузок.
constexpr uint8_t kFailureLight = 1u << 0;
constexpr uint8_t kFailureHeater = 1u << 1;
constexpr uint8_t kFailureCompressor = 1u << 2;
constexpr uint8_t kFailureFans = 1u << 3;
constexpr uint8_t kFailurePump = 1u << 4;
constexpr uint8_t kFailureInconsistent = 1u << 5;

/// @brief Управление нагрузками через три релейных модуля.
///
/// @details Единственное место, где логическое состояние нагрузки превращается
/// в команды каналам. Правила:
///
/// - нормально-замкнутый контакт компрессора инвертирует уровень, поэтому
///   состояние нагрузки нельзя выводить из значения команды (AGENTS.md §9.3.3);
/// - оба канала освещения переключаются одновременно;
/// - в шину пишутся только изменения, иначе каждый проход цикла занимал бы
///   I²C-шину одинаковыми командами;
/// - модули инициализируются до первой команды, а нагрузки при старте
///   переводятся в безопасное состояние (план §P4.4).
class RelayController {
public:
  /// @brief Создать контроллер.
  /// @param bus Шина реле.
  explicit RelayController(io::RelayBus& bus) noexcept;

  /// @brief Инициализировать модули, задать частоту ШИМ и применить безопасное
  /// состояние.
  /// @param pwm_freq_hz Требуемая частота ШИМ насоса, Гц.
  /// @return true, если все модули ответили и безопасное состояние записано.
  bool begin(uint16_t pwm_freq_hz);

  /// @brief Применить требуемое состояние нагрузок.
  /// @return false, если набор несогласован или хотя бы одна запись не удалась.
  bool apply(const LoadDemand& demand);

  /// @brief Вернуть нагрузки в безопасное состояние.
  bool applySafe();

  /// @brief Состояние, которое контроллер считает применённым.
  [[nodiscard]] const LoadDemand& applied() const noexcept { return _applied; }

  /// @brief Маска отказавших частей последней операции `apply()`.
  /// @return Ноль, если последняя операция прошла; биты `kFailure*` иначе.
  [[nodiscard]] uint8_t lastFailureMask() const noexcept { return _last_failure_mask; }

  /// @brief Частота ШИМ, приведённая к диапазону модуля.
  [[nodiscard]] uint16_t pwmFrequency() const noexcept { return _pwm_freq_hz; }

  /// @brief Доступен ли модуль на шине.
  [[nodiscard]] bool isModuleAvailable(RelayModule module) const noexcept;

  /// @brief Сверить записанное состояние с фактическим.
  /// @return Число расхождений (0 — всё совпало).
  ///
  /// @details Единственный способ убедиться, что команда дошла: библиотека
  /// модуля не подтверждает запись.
  [[nodiscard]] uint8_t verify() const;

private:
  bool write(const LoadDemand& demand, bool force);
  bool writeDigital(RelayModule module, uint8_t channel, bool high);
  bool readDigital(RelayModule module, uint8_t channel, bool& high) const;
  bool applyLight(LoadState state, bool force);
  bool applyHeater(LoadState state, bool force);
  bool applyCompressor(LoadState state, bool force);
  bool applyFans(LoadState state, bool force);
  bool applyPump(uint16_t level, bool force);

  io::RelayBus& _bus;
  LoadDemand _applied;
  uint16_t _pwm_freq_hz;
  bool _available[kRelayModuleCount];
  uint8_t _last_failure_mask;
};

}  // namespace relays
}  // namespace hydro
