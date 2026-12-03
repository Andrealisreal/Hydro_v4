#include "hydro/web/service_form.hpp"

#include <cstring>

namespace hydro {
namespace web {
namespace {

using hydro::service::ServiceChannel;

/// @brief Канал по имени в токене.
bool channelFromName(const char* name, size_t length, ServiceChannel& channel) noexcept {
  struct Entry {
    const char* name;
    ServiceChannel channel;
  };
  static const Entry kEntries[] = {
      {"fans", ServiceChannel::kFans},
      {"pump", ServiceChannel::kPump},
      {"light", ServiceChannel::kLight},
      {"heater", ServiceChannel::kHeater},
      {"compressor", ServiceChannel::kCompressor},
  };
  for (uint8_t index = 0; index < sizeof(kEntries) / sizeof(kEntries[0]); ++index) {
    const size_t name_length = std::strlen(kEntries[index].name);
    if (length == name_length && std::memcmp(name, kEntries[index].name, length) == 0) {
      channel = kEntries[index].channel;
      return true;
    }
  }
  return false;
}

bool equals(const char* text, size_t length, const char* expected) noexcept {
  const size_t expected_length = std::strlen(expected);
  return length == expected_length && std::memcmp(text, expected, length) == 0;
}

}  // namespace

bool parseServiceCommand(const char* body, size_t length, ServiceAction& action,
                         service::ServiceChannel& channel, bool& on) noexcept {
  if (body == nullptr || length == 0) {
    return false;
  }

  const char* token = body;
  size_t token_length = length;

  // Отбросить переводы строк и пробелы по краям: браузер добавляет CRLF.
  while (token_length > 0 && (token[0] == ' ' || token[0] == '\r' || token[0] == '\n')) {
    ++token;
    --token_length;
  }
  while (token_length > 0 && (token[token_length - 1] == ' ' || token[token_length - 1] == '\r' ||
                              token[token_length - 1] == '\n')) {
    --token_length;
  }

  // Прислали поле `command=...` — разбирать нужно значение.
  for (size_t index = 0; index < token_length; ++index) {
    if (token[index] == '=') {
      token_length -= index + 1;
      token += index + 1;
      break;
    }
  }

  if (equals(token, token_length, "manual_watering") ||
      equals(token, token_length, "watering_start")) {
    action = ServiceAction::kManualWatering;
    channel = ServiceChannel::kPump;
    on = true;
    return true;
  }
  if (equals(token, token_length, "all_off")) {
    action = ServiceAction::kAllOff;
    return true;
  }
  if (equals(token, token_length, "exit")) {
    action = ServiceAction::kExit;
    return true;
  }
  if (equals(token, token_length, "reboot")) {
    action = ServiceAction::kReboot;
    return true;
  }

  // Разделитель канала и действия — последнее подчёркивание: у имени канала
  // его нет, поэтому разделение однозначно.
  size_t underscore = token_length;
  for (size_t index = 0; index < token_length; ++index) {
    if (token[index] == '_') {
      underscore = index;
    }
  }
  if (underscore == token_length || underscore == 0) {
    return false;
  }

  if (!channelFromName(token, underscore, channel)) {
    return false;
  }
  if (equals(token + underscore + 1, token_length - underscore - 1, "on")) {
    action = ServiceAction::kSetChannel;
    on = true;
    return true;
  }
  if (equals(token + underscore + 1, token_length - underscore - 1, "off")) {
    action = ServiceAction::kSetChannel;
    on = false;
    return true;
  }
  return false;
}

}  // namespace web
}  // namespace hydro