#include "hydro/web/mqtt_form.hpp"

#include <cstring>

namespace hydro {
namespace web {
namespace {

struct KeyName {
  const char* name;
  mqtt::FieldId field;
};

constexpr KeyName kFields[] = {
    {"enabled", mqtt::FieldId::kEnabled},
    {"host", mqtt::FieldId::kHost},
    {"port", mqtt::FieldId::kPort},
    {"username", mqtt::FieldId::kUsername},
    {"password", mqtt::FieldId::kPassword},
    {"device_id", mqtt::FieldId::kDeviceId},
    {"root_topic", mqtt::FieldId::kRootTopic},
};

bool equals(const char* text, size_t length, const char* expected) noexcept {
  return length == std::strlen(expected) && std::memcmp(text, expected, length) == 0;
}

bool parseUnsigned(const char* text, size_t length, uint32_t& out) noexcept {
  if (length == 0 || length > 5) {
    return false;
  }
  uint32_t value = 0;
  for (size_t index = 0; index < length; ++index) {
    if (text[index] < '0' || text[index] > '9') {
      return false;
    }
    value = value * 10u + static_cast<uint32_t>(text[index] - '0');
  }
  out = value;
  return true;
}

bool findField(const char* name, size_t length, mqtt::FieldId& field) noexcept {
  for (const KeyName& item : kFields) {
    if (equals(name, length, item.name)) {
      field = item.field;
      return true;
    }
  }
  return false;
}

bool copyValue(const char* value, size_t length, char* out, size_t capacity) noexcept {
  if (length + 1 > capacity) {
    return false;
  }
  std::memcpy(out, value, length);
  out[length] = '\0';
  return true;
}

}  // namespace

const char* mqttFormFieldName(mqtt::FieldId field) noexcept {
  for (const KeyName& item : kFields) {
    if (item.field == field) {
      return item.name;
    }
  }
  return "unknown";
}

bool parseMqttForm(const char* body, size_t length, mqtt::MqttSettings& out,
                   mqtt::FieldId& failed_field) noexcept {
  failed_field = mqtt::FieldId::kNone;
  if (body == nullptr || length == 0) {
    failed_field = mqtt::FieldId::kSchemaVersion;
    return false;
  }

  mqtt::MqttSettings parsed = mqtt::kDefaults;
  parsed.schema_version = mqtt::kSchemaVersion;
  bool seen[sizeof(kFields) / sizeof(kFields[0])] = {};
  size_t position = 0;
  while (position < length) {
    size_t end = position;
    // The form is sent as text/plain. An ampersand is ordinary password data,
    // not a field separator as it would be for application/x-www-form-urlencoded.
    while (end < length && body[end] != '\n') {
      ++end;
    }
    size_t line_end = end;
    if (line_end > position && body[line_end - 1] == '\r') {
      --line_end;
    }
    const char* line = body + position;
    const size_t line_length = line_end - position;
    size_t separator = line_length;
    for (size_t index = 0; index < line_length; ++index) {
      if (line[index] == '=') {
        separator = index;
        break;
      }
    }
    if (separator != line_length) {
      mqtt::FieldId field = mqtt::FieldId::kNone;
      if (findField(line, separator, field)) {
        const char* value = line + separator + 1;
        const size_t value_length = line_length - separator - 1;
        bool accepted = true;
        switch (field) {
          case mqtt::FieldId::kEnabled:
            parsed.enabled = equals(value, value_length, "on");
            accepted = parsed.enabled || equals(value, value_length, "off");
            break;
          case mqtt::FieldId::kPort: {
            uint32_t port = 0;
            accepted = parseUnsigned(value, value_length, port) && port <= 65535u;
            parsed.port = static_cast<uint16_t>(port);
            break;
          }
          case mqtt::FieldId::kHost:
            accepted = copyValue(value, value_length, parsed.host, sizeof(parsed.host));
            break;
          case mqtt::FieldId::kUsername:
            accepted = copyValue(value, value_length, parsed.username, sizeof(parsed.username));
            break;
          case mqtt::FieldId::kPassword:
            accepted = copyValue(value, value_length, parsed.password, sizeof(parsed.password));
            break;
          case mqtt::FieldId::kDeviceId:
            accepted = copyValue(value, value_length, parsed.device_id, sizeof(parsed.device_id));
            break;
          case mqtt::FieldId::kRootTopic:
            accepted = copyValue(value, value_length, parsed.root_topic, sizeof(parsed.root_topic));
            break;
          default:
            accepted = false;
            break;
        }
        if (!accepted) {
          failed_field = field;
          return false;
        }
        for (size_t index = 0; index < sizeof(kFields) / sizeof(kFields[0]); ++index) {
          if (kFields[index].field == field) {
            seen[index] = true;
          }
        }
      }
    }
    position = end < length ? end + 1 : length;
  }
  for (size_t index = 0; index < sizeof(kFields) / sizeof(kFields[0]); ++index) {
    if (!seen[index]) {
      failed_field = kFields[index].field;
      return false;
    }
  }
  out = parsed;
  return true;
}

}  // namespace web
}  // namespace hydro