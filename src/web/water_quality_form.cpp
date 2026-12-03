#include "hydro/web/water_quality_form.hpp"

#include <cmath>
#include <cstdio>
#include <cstring>

namespace hydro {
namespace web {
namespace {

bool equals(const char* value, size_t length, const char* expected) noexcept {
  return std::strlen(expected) == length && std::memcmp(value, expected, length) == 0;
}

bool parseUnsigned(const char* value, size_t length, uint32_t& out) noexcept {
  if (length == 0 || length > 5) {
    return false;
  }
  uint32_t result = 0;
  for (size_t index = 0; index < length; ++index) {
    if (value[index] < '0' || value[index] > '9') {
      return false;
    }
    result = result * 10u + static_cast<uint32_t>(value[index] - '0');
  }
  out = result;
  return true;
}

bool parsePhMilli(const char* value, size_t length, uint16_t& out) noexcept {
  if (length == 0 || length > 6) {
    return false;
  }
  size_t dot = length;
  for (size_t index = 0; index < length; ++index) {
    if (value[index] == '.') {
      if (dot != length) {
        return false;
      }
      dot = index;
    }
  }
  const size_t whole_length = dot == length ? length : dot;
  const size_t fraction_length = dot == length ? 0 : length - dot - 1;
  if (whole_length == 0 || fraction_length > 3) {
    return false;
  }
  uint32_t whole = 0;
  if (!parseUnsigned(value, whole_length, whole) || whole > 14) {
    return false;
  }
  uint32_t fraction = 0;
  if (fraction_length > 0 && !parseUnsigned(value + dot + 1, fraction_length, fraction)) {
    return false;
  }
  if (fraction_length == 1) {
    fraction *= 100u;
  } else if (fraction_length == 2) {
    fraction *= 10u;
  }
  const uint32_t result = whole * 1000u + fraction;
  if (result > 14000u) {
    return false;
  }
  out = static_cast<uint16_t>(result);
  return true;
}

bool parseValue(const char* value, size_t length, sensors::WaterQualityChannel channel,
                uint16_t& out) noexcept {
  if (channel == sensors::WaterQualityChannel::kPh) {
    return parsePhMilli(value, length, out);
  }
  uint32_t parsed = 0;
  if (!parseUnsigned(value, length, parsed) || parsed > 10000u) {
    return false;
  }
  out = static_cast<uint16_t>(parsed);
  return true;
}

}  // namespace

bool parseWaterQualityCalibrationForm(const char* body, size_t length,
                                      WaterQualityCalibrationCommand& out) noexcept {
  if (body == nullptr || length == 0) {
    return false;
  }
  bool has_channel = false;
  bool has_stage = false;
  bool has_value = false;
  sensors::WaterQualityChannel channel = sensors::WaterQualityChannel::kPh;
  uint8_t stage = 0;
  uint16_t value = 0;

  size_t position = 0;
  while (position < length) {
    size_t end = position;
    while (end < length && body[end] != '\n' && body[end] != '&') {
      ++end;
    }
    const char* line = body + position;
    const size_t line_length = end - position;
    size_t separator = line_length;
    for (size_t index = 0; index < line_length; ++index) {
      if (line[index] == '=') {
        separator = index;
        break;
      }
    }
    if (separator != line_length) {
      const char* field = line;
      const char* field_value = line + separator + 1;
      const size_t field_value_length = line_length - separator - 1;
      if (equals(field, separator, "channel")) {
        if (equals(field_value, field_value_length, "ph")) {
          channel = sensors::WaterQualityChannel::kPh;
        } else if (equals(field_value, field_value_length, "tds")) {
          channel = sensors::WaterQualityChannel::kTds;
        } else {
          return false;
        }
        has_channel = true;
      } else if (equals(field, separator, "stage")) {
        uint32_t parsed = 0;
        if (!parseUnsigned(field_value, field_value_length, parsed) || parsed < 1 || parsed > 2) {
          return false;
        }
        stage = static_cast<uint8_t>(parsed);
        has_stage = true;
      } else if (equals(field, separator, "value")) {
        // channel is required before value to keep validation unambiguous.
        if (!has_channel || !parseValue(field_value, field_value_length, channel, value)) {
          return false;
        }
        has_value = true;
      }
    }
    position = end < length ? end + 1 : length;
  }

  if (!has_channel || !has_stage || !has_value) {
    return false;
  }
  out.channel = channel;
  out.stage = stage;
  out.value = value;
  return true;
}

void formatWaterQualityCalibrationError(const char* message, char* out, size_t capacity) noexcept {
  if (out == nullptr || capacity == 0) {
    return;
  }
  std::snprintf(out, capacity, "Калибровка отклонена: %s",
                message == nullptr ? "ошибка формы" : message);
}

}  // namespace web
}  // namespace hydro