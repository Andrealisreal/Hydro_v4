#include "hydro/mqtt/mqtt_settings.hpp"

#include <cstring>

namespace hydro {
namespace mqtt {
namespace {

bool validTerminated(const char* value, size_t capacity, bool allow_empty,
                     bool allow_space) noexcept {
  if (value == nullptr) {
    return false;
  }
  size_t length = 0;
  while (length < capacity && value[length] != '\0') {
    ++length;
  }
  if (length == capacity || (!allow_empty && length == 0)) {
    return false;
  }
  for (size_t index = 0; index < length; ++index) {
    const unsigned char symbol = static_cast<unsigned char>(value[index]);
    if (symbol < 0x20u || symbol == 0x7Fu || (!allow_space && symbol == ' ')) {
      return false;
    }
  }
  return true;
}

bool validHost(const char* value) noexcept {
  if (!validTerminated(value, kHostLength, false, false)) {
    return false;
  }
  for (size_t index = 0; value[index] != '\0'; ++index) {
    const char symbol = value[index];
    const bool ascii_letter = (symbol >= 'a' && symbol <= 'z') || (symbol >= 'A' && symbol <= 'Z');
    const bool digit = symbol >= '0' && symbol <= '9';
    if (!ascii_letter && !digit && symbol != '.' && symbol != '-') {
      return false;
    }
  }
  return true;
}

bool validDeviceId(const char* value) noexcept {
  if (!validTerminated(value, kDeviceIdLength, false, false)) {
    return false;
  }
  for (size_t index = 0; value[index] != '\0'; ++index) {
    const char symbol = value[index];
    const bool ascii_letter = (symbol >= 'a' && symbol <= 'z') || (symbol >= 'A' && symbol <= 'Z');
    const bool digit = symbol >= '0' && symbol <= '9';
    if (!ascii_letter && !digit && symbol != '-' && symbol != '_') {
      return false;
    }
  }
  return true;
}

bool validRootTopic(const char* value) noexcept {
  if (!validTerminated(value, kRootTopicLength, false, false)) {
    return false;
  }
  for (size_t index = 0; value[index] != '\0'; ++index) {
    const unsigned char symbol = static_cast<unsigned char>(value[index]);
    if (symbol == '#' || symbol == '+' || symbol == '\r' || symbol == '\n') {
      return false;
    }
  }
  return true;
}

}  // namespace

const char* fieldName(FieldId field) noexcept {
  switch (field) {
    case FieldId::kNone:
      return "none";
    case FieldId::kSchemaVersion:
      return "schema_version";
    case FieldId::kEnabled:
      return "enabled";
    case FieldId::kHost:
      return "host";
    case FieldId::kPort:
      return "port";
    case FieldId::kUsername:
      return "username";
    case FieldId::kPassword:
      return "password";
    case FieldId::kDeviceId:
      return "device_id";
    case FieldId::kRootTopic:
      return "root_topic";
  }
  return "unknown";
}

const char* toString(ConnectionState state) noexcept {
  switch (state) {
    case ConnectionState::kDisabled:
      return "disabled";
    case ConnectionState::kWaitingForWifi:
      return "waiting_wifi";
    case ConnectionState::kConnecting:
      return "connecting";
    case ConnectionState::kConnected:
      return "connected";
    case ConnectionState::kBackoff:
      return "backoff";
  }
  return "unknown";
}

ValidationResult validate(const MqttSettings& settings) noexcept {
  if (settings.schema_version != kSchemaVersion) {
    return ValidationResult{FieldId::kSchemaVersion};
  }
  if (settings.port == 0) {
    return ValidationResult{FieldId::kPort};
  }
  if (!validDeviceId(settings.device_id)) {
    return ValidationResult{FieldId::kDeviceId};
  }
  if (!validRootTopic(settings.root_topic)) {
    return ValidationResult{FieldId::kRootTopic};
  }

  const bool allow_empty_connection = !settings.enabled;
  if (!validTerminated(settings.host, kHostLength, allow_empty_connection, false) ||
      (settings.host[0] != '\0' && !validHost(settings.host))) {
    return ValidationResult{FieldId::kHost};
  }
  if (!validTerminated(settings.username, kUsernameLength, true, false)) {
    return ValidationResult{FieldId::kUsername};
  }
  if (!validTerminated(settings.password, kPasswordLength, true, true)) {
    return ValidationResult{FieldId::kPassword};
  }
  if (settings.enabled && settings.host[0] == '\0') {
    return ValidationResult{FieldId::kHost};
  }
  return ValidationResult{FieldId::kNone};
}

bool operator==(const MqttSettings& lhs, const MqttSettings& rhs) noexcept {
  return lhs.schema_version == rhs.schema_version && lhs.enabled == rhs.enabled &&
         lhs.port == rhs.port && std::strcmp(lhs.host, rhs.host) == 0 &&
         std::strcmp(lhs.username, rhs.username) == 0 &&
         std::strcmp(lhs.password, rhs.password) == 0 &&
         std::strcmp(lhs.device_id, rhs.device_id) == 0 &&
         std::strcmp(lhs.root_topic, rhs.root_topic) == 0;
}

bool operator!=(const MqttSettings& lhs, const MqttSettings& rhs) noexcept {
  return !(lhs == rhs);
}

}  // namespace mqtt
}  // namespace hydro