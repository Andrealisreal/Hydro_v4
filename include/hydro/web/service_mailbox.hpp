#pragma once

#include <atomic>
#include <cstdint>

#include "hydro/service/service_mode.hpp"

namespace hydro {
namespace web {

/// @brief Действие сервисной команды.
enum class ServiceAction : uint8_t {
  kSetChannel = 0,  ///< Включить или выключить один канал.
  kManualWatering,  ///< Немедленный разовый полив по текущей стадии.
  kAllOff,          ///< Снять все каналы, оставив сеанс.
  kExit,            ///< Завершить сеанс и снять каналы.
  kReboot,          ///< Перезагрузить контроллер (нагрузки выключаются на время старта).
};

/// @brief Одна команда сервисного режима.
struct ServiceCommand {
  uint32_t sequence;                ///< Номер команды.
  ServiceAction action;             ///< Что сделать.
  service::ServiceChannel channel;  ///< Канал; осмысленен для kSetChannel.
  bool on;  ///< Включить (true) или выключить; для ручного полива не используется.
};

/// @brief Результат исполнения команды.
struct ServiceResult {
  uint32_t sequence;           ///< Номер команды, к которой относится результат.
  bool accepted;               ///< Команда выполнена.
  service::DenyReason reason;  ///< Причина отказа при accepted == false.
};

/// @brief Очередь команд «веб → цикл управления» (план §P11.2).
///
/// @details Веб не пишет в реле сам: он кладёт команду, цикл управления
/// исполняет её и публикует результат (AGENTS.md §10.4). Очередь на 8 команд:
/// оператор может нажать несколько кнопок подряд, но копить команды бесконечно
/// нельзя — это маскировало бы задержку исполнения.
///
/// Результаты хранятся отдельно от команд: веб ищет свой результат по номеру,
/// поэтому чужая команда не «съедает» подтверждение.
class ServiceMailbox {
public:
  /// @brief Ёмкость очереди команд.
  static constexpr uint8_t kCapacity = 8;

  /// @brief Положить команду в очередь.
  /// @param action Действие.
  /// @param channel Канал (для kSetChannel).
  /// @param on Включить или выключить.
  /// @param sequence Номер команды, присвоенный при приёме.
  /// @return false, если очередь заполнена.
  bool submit(ServiceAction action, service::ServiceChannel channel, bool on,
              uint32_t& sequence) noexcept;

  /// @brief Забрать старейшую команду. Вызывается циклом управления.
  bool take(ServiceCommand& command) noexcept;

  /// @brief Опубликовать результат исполнения.
  void publishResult(const ServiceResult& result) noexcept;

  /// @brief Забрать свой результат по номеру команды.
  bool takeResult(uint32_t sequence, ServiceResult& result) noexcept;

  /// @brief Сколько команд ждёт исполнения.
  [[nodiscard]] uint8_t pendingCount() const noexcept;

private:
  void lock() const noexcept;
  void unlock() const noexcept;

  mutable std::atomic<bool> _busy{false};
  ServiceCommand _commands[kCapacity]{};
  uint8_t _head = 0;
  uint8_t _count = 0;
  uint32_t _next_sequence = 1;

  ServiceResult _results[kCapacity]{};
  uint8_t _result_count = 0;
};

}  // namespace web
}  // namespace hydro