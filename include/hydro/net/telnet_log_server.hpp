#pragma once

#include <WiFi.h>
#include <cstdint>

#include "hydro/log/log_manager.hpp"
#include "hydro/log/log_sink.hpp"

namespace hydro {
namespace net {

/// @brief Порт Telnet-журнала (AGENTS.md §10.9).
constexpr uint16_t kTelnetPort = 23;

/// @brief Максимум одновременных Telnet-клиентов.
constexpr uint8_t kTelnetMaxClients = 4;

/// @brief Живой поток журнала в Telnet.
///
/// @details Реализует `log::LogSink`, поэтому ядро журнала не знает про сокеты:
/// одна и та же строка уходит и в Serial, и всем Telnet-клиентам.
///
/// Новому клиенту сразу отдаётся накопленное RAM-кольцо: иначе оператор,
/// подключившийся после события, увидел бы пустой экран и не отличил бы
/// «событий не было» от «поток сломан».
///
/// Лишние клиенты сверх `kTelnetMaxClients` получают строку `busy` и
/// отключаются: молчаливое закрытие оператор принимает за сбой сети.
class TelnetLogServer : public log::LogSink {
public:
  /// @brief Привязать журнал, из которого отдаётся история при подключении.
  /// @param journal Журнал; должен жить дольше сервера.
  void setJournal(const log::LogManager* journal) noexcept { _journal = journal; }

  /// @brief Запустить слушающий сокет. Вызывается после подключения к сети.
  void begin();

  /// @brief Принять новых клиентов и отбросить отключившихся.
  ///
  /// @details Вызывается из `loop()`: без этого сокет не отдаёт подключения.
  void update();

  /// @brief Разослать строку журнала всем клиентам.
  void write(const char* line, uint16_t length) override;

  /// @brief Признак запущенного сокета.
  [[nodiscard]] bool isStarted() const noexcept { return _started; }

  /// @brief Число подключённых клиентов.
  [[nodiscard]] uint8_t clientCount() noexcept;

  /// @brief Сколько подключений отклонено из-за занятости.
  [[nodiscard]] uint32_t rejectedTotal() const noexcept { return _rejected; }

private:
  /// @brief Отдать клиенту накопленные записи журнала.
  void sendBacklog(WiFiClient& client) noexcept;

  WiFiServer _server{kTelnetPort};
  WiFiClient _clients[kTelnetMaxClients];
  const log::LogManager* _journal = nullptr;
  bool _started = false;
  uint32_t _rejected = 0;
};

}  // namespace net
}  // namespace hydro