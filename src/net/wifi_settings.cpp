#include "hydro/net/wifi_settings.hpp"

#include <cstring>

namespace hydro {
namespace net {
namespace {

constexpr uint32_t kMagic = 0x53494648u;  // "HFIS" in little-endian.
constexpr uint16_t kSchemaVersion = 1;
constexpr size_t kHeaderSize = 2U + 1U;
constexpr size_t kCrcSize = 4U;

size_t boundedLength(const char* value, size_t capacity) noexcept {
  if (value == nullptr) {
    return capacity;
  }
  size_t length = 0;
  while (length < capacity && value[length] != '\0') {
    ++length;
  }
  return length;
}

bool printable(const char* value, size_t capacity, size_t& length) noexcept {
  length = boundedLength(value, capacity);
  if (length == capacity) {
    return false;
  }
  for (size_t index = 0; index < length; ++index) {
    const unsigned char symbol = static_cast<unsigned char>(value[index]);
    if (symbol < 0x20U || symbol == 0x7FU) {
      return false;
    }
  }
  return true;
}

uint32_t crc32(const uint8_t* data, size_t length) noexcept {
  uint32_t crc = 0xFFFFFFFFu;
  for (size_t index = 0; index < length; ++index) {
    crc ^= data[index];
    for (uint8_t bit = 0; bit < 8; ++bit) {
      crc = (crc & 1U) != 0U ? (crc >> 1U) ^ 0xEDB88320u : crc >> 1U;
    }
  }
  return ~crc;
}

void put16(uint8_t* out, size_t& offset, uint16_t value) noexcept {
  out[offset++] = static_cast<uint8_t>(value & 0xFFU);
  out[offset++] = static_cast<uint8_t>(value >> 8U);
}

void put32(uint8_t* out, size_t& offset, uint32_t value) noexcept {
  out[offset++] = static_cast<uint8_t>(value & 0xFFU);
  out[offset++] = static_cast<uint8_t>((value >> 8U) & 0xFFU);
  out[offset++] = static_cast<uint8_t>((value >> 16U) & 0xFFU);
  out[offset++] = static_cast<uint8_t>(value >> 24U);
}

uint16_t get16(const uint8_t* data, size_t& offset) noexcept {
  const uint16_t value =
      static_cast<uint16_t>(data[offset]) | (static_cast<uint16_t>(data[offset + 1U]) << 8U);
  offset += 2U;
  return value;
}

uint32_t get32(const uint8_t* data, size_t& offset) noexcept {
  const uint32_t value = static_cast<uint32_t>(data[offset]) |
                         (static_cast<uint32_t>(data[offset + 1U]) << 8U) |
                         (static_cast<uint32_t>(data[offset + 2U]) << 16U) |
                         (static_cast<uint32_t>(data[offset + 3U]) << 24U);
  offset += 4U;
  return value;
}

void putText(uint8_t* out, size_t& offset, const char* value, size_t capacity) noexcept {
  std::memcpy(out + offset, value, capacity);
  offset += capacity;
}

void getText(const uint8_t* data, size_t& offset, char* out, size_t capacity) noexcept {
  std::memcpy(out, data + offset, capacity);
  out[capacity - 1U] = '\0';
  offset += capacity;
}

}  // namespace

void setWifiDefaults(WifiSettings& settings) noexcept {
  std::memset(&settings, 0, sizeof(settings));
  settings.schema_version = kSchemaVersion;
  (void)copyWifiText(settings.ap_password, sizeof(settings.ap_password), kDefaultWifiApPassword);
}

bool copyWifiText(char* destination, size_t capacity, const char* source) noexcept {
  if (destination == nullptr || source == nullptr || capacity == 0) {
    return false;
  }
  const size_t length = std::strlen(source);
  if (length >= capacity) {
    return false;
  }
  std::memcpy(destination, source, length + 1U);
  return true;
}

bool validateWifiSettings(const WifiSettings& settings, WifiValidationError& error) noexcept {
  error = WifiValidationError::kNone;
  if (settings.schema_version != kSchemaVersion) {
    error = WifiValidationError::kSchemaVersion;
    return false;
  }
  if (settings.profile_count > kWifiMaxProfiles) {
    error = WifiValidationError::kProfileCount;
    return false;
  }

  size_t ap_length = 0;
  if (!printable(settings.ap_password, sizeof(settings.ap_password), ap_length) || ap_length < 8U ||
      ap_length > 63U) {
    error = WifiValidationError::kApPassword;
    return false;
  }

  for (uint8_t index = 0; index < settings.profile_count; ++index) {
    size_t ssid_length = 0;
    if (!printable(settings.profiles[index].ssid, sizeof(settings.profiles[index].ssid),
                   ssid_length) ||
        ssid_length == 0 || ssid_length > 32U) {
      error = WifiValidationError::kSsid;
      return false;
    }
    size_t password_length = 0;
    if (!printable(settings.profiles[index].password, sizeof(settings.profiles[index].password),
                   password_length) ||
        (password_length != 0 && (password_length < 8U || password_length > 63U))) {
      error = WifiValidationError::kPassword;
      return false;
    }
    for (uint8_t other = 0; other < index; ++other) {
      if (std::strcmp(settings.profiles[index].ssid, settings.profiles[other].ssid) == 0) {
        error = WifiValidationError::kDuplicateSsid;
        return false;
      }
    }
  }
  return true;
}

bool equalWifiSettings(const WifiSettings& lhs, const WifiSettings& rhs) noexcept {
  if (lhs.schema_version != rhs.schema_version || lhs.profile_count != rhs.profile_count ||
      std::strcmp(lhs.ap_password, rhs.ap_password) != 0) {
    return false;
  }
  for (uint8_t index = 0; index < kWifiMaxProfiles; ++index) {
    if (std::strcmp(lhs.profiles[index].ssid, rhs.profiles[index].ssid) != 0 ||
        std::strcmp(lhs.profiles[index].password, rhs.profiles[index].password) != 0) {
      return false;
    }
  }
  return true;
}

size_t encodeWifiSettings(const WifiSettings& settings, uint8_t* out, size_t capacity) noexcept {
  WifiValidationError error = WifiValidationError::kNone;
  if (out == nullptr || capacity < kWifiSettingsEncodedSize ||
      !validateWifiSettings(settings, error)) {
    return 0;
  }
  size_t offset = 0;
  put16(out, offset, kSchemaVersion);
  out[offset++] = settings.profile_count;
  for (uint8_t index = 0; index < kWifiMaxProfiles; ++index) {
    putText(out, offset, settings.profiles[index].ssid, sizeof(settings.profiles[index].ssid));
    putText(out, offset, settings.profiles[index].password,
            sizeof(settings.profiles[index].password));
  }
  putText(out, offset, settings.ap_password, sizeof(settings.ap_password));
  const uint32_t checksum = crc32(out, offset);
  put32(out, offset, checksum);
  return offset;
}

WifiDecodeStatus decodeWifiSettings(const uint8_t* data, size_t length,
                                    WifiSettings& out) noexcept {
  if (data == nullptr || length < kHeaderSize + kCrcSize) {
    return WifiDecodeStatus::kNotEnoughData;
  }
  if (length != kWifiSettingsEncodedSize) {
    return WifiDecodeStatus::kBadLength;
  }
  size_t offset = 0;
  const uint16_t version = get16(data, offset);
  if (version != kSchemaVersion) {
    return WifiDecodeStatus::kUnsupportedVersion;
  }
  WifiSettings decoded{};
  decoded.schema_version = version;
  decoded.profile_count = data[offset++];
  for (uint8_t index = 0; index < kWifiMaxProfiles; ++index) {
    getText(data, offset, decoded.profiles[index].ssid, sizeof(decoded.profiles[index].ssid));
    getText(data, offset, decoded.profiles[index].password,
            sizeof(decoded.profiles[index].password));
  }
  getText(data, offset, decoded.ap_password, sizeof(decoded.ap_password));
  const uint32_t expected = get32(data, offset);
  if (crc32(data, kWifiSettingsEncodedSize - kCrcSize) != expected) {
    return WifiDecodeStatus::kBadCrc;
  }
  WifiValidationError error = WifiValidationError::kNone;
  if (!validateWifiSettings(decoded, error)) {
    return WifiDecodeStatus::kInvalid;
  }
  out = decoded;
  return WifiDecodeStatus::kOk;
}

}  // namespace net
}  // namespace hydro