#include "hydro/net/telnet_log_server.hpp"

#include <Arduino.h>

#include "hydro/log/log_record.hpp"

namespace hydro {
namespace net {
namespace {

/// @brief Ответ клиенту, когда все места заняты.
const char kBusyMessage[] = "busy: log has 4 clients already, try later\n";

}  // namespace

void TelnetLogServer::begin() {
  if (_started) {
    return;
  }
  _server.begin();
  _server.setNoDelay(true);
  _started = true;
  Serial.printf(F("[telnet] log stream on port %u, up to %u clients\n"),
                static_cast<unsigned>(kTelnetPort), static_cast<unsigned>(kTelnetMaxClients));
}

void TelnetLogServer::update() {
  if (!_started) {
    return;
  }

  // Отключившиеся клиенты освобождают место до приёма новых: иначе слот
  // останется занятым призраком и отказ придёт при свободном канале.
  for (uint8_t i = 0; i < kTelnetMaxClients; ++i) {
    if (_clients[i] && !_clients[i].connected()) {
      _clients[i].stop();
    }
  }

  while (_server.hasClient()) {
    WiFiClient incoming = _server.accept();
    if (!incoming) {
      break;
    }

    bool accepted = false;
    for (uint8_t i = 0; i < kTelnetMaxClients; ++i) {
      if (!_clients[i]) {
        _clients[i] = incoming;
        accepted = true;
        sendBacklog(_clients[i]);
        Serial.printf(F("[telnet] client %u connected, total %u\n"), static_cast<unsigned>(i),
                      static_cast<unsigned>(clientCount()));
        break;
      }
    }
    if (!accepted) {
      ++_rejected;
      incoming.write(reinterpret_cast<const uint8_t*>(kBusyMessage), sizeof(kBusyMessage) - 1);
      incoming.stop();
    }
  }

  // Вход не используется, но невычитанные байты заполняют буфер сокета и
  // в итоге рвут соединение. Читаем и выбрасываем.
  for (uint8_t i = 0; i < kTelnetMaxClients; ++i) {
    if (_clients[i]) {
      while (_clients[i].available() > 0) {
        _clients[i].read();
      }
    }
  }
}

void TelnetLogServer::write(const char* line, uint16_t length) {
  if (!_started || line == nullptr || length == 0) {
    return;
  }
  const uint8_t* data = reinterpret_cast<const uint8_t*>(line);
  for (uint8_t i = 0; i < kTelnetMaxClients; ++i) {
    if (_clients[i] && _clients[i].connected()) {
      _clients[i].write(data, length);
    }
  }
}

uint8_t TelnetLogServer::clientCount() noexcept {
  uint8_t count = 0;
  for (uint8_t i = 0; i < kTelnetMaxClients; ++i) {
    if (_clients[i] && _clients[i].connected()) {
      ++count;
    }
  }
  return count;
}

void TelnetLogServer::sendBacklog(WiFiClient& client) noexcept {
  if (_journal == nullptr) {
    return;
  }
  const log::LogRing& ring = _journal->ring();
  // Отдаём всё, что накопилось в RAM-кольце, до первых живых событий.
  // Формат тот же, что у потока: клиент может сохранять вывод в файл как есть.
  char line[log::kLogLineSize];
  for (uint8_t i = 0; i < ring.size(); ++i) {
    const log::LogRecord record = ring.at(i);
    const uint16_t length = log::formatRecord(record, line, sizeof(line));
    if (length > 0) {
      client.write(reinterpret_cast<const uint8_t*>(line), length);
    }
  }
}

}  // namespace net
}  // namespace hydro