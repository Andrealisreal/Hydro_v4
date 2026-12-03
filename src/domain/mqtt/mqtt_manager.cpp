#include "hydro/mqtt/mqtt_manager.hpp"

#include <cstring>

#include "hydro/settings/codec.hpp"

namespace hydro {
namespace mqtt {
namespace {

constexpr uint32_t kBlobMagic = 0x544D4859u;  // "YHMT" in little-endian.
constexpr size_t kHeaderSize = 8;
constexpr size_t kMaxPayloadSize = 360;
constexpr size_t kBlobSize = kHeaderSize + kMaxPayloadSize + 4;

void putU16(uint8_t* data, size_t& offset, uint16_t value) noexcept {
  data[offset++] = static_cast<uint8_t>(value & 0xFFu);
  data[offset++] = static_cast<uint8_t>((value >> 8) & 0xFFu);
}

uint16_t getU16(const uint8_t* data, size_t& offset) noexcept {
  const uint16_t low = data[offset++];
  const uint16_t high = data[offset++];
  return static_cast<uint16_t>(low | (high << 8));
}

void putText(uint8_t* data, size_t& offset, const char* text, size_t capacity) noexcept {
  size_t length = 0;
  while (length + 1 < capacity && text[length] != '\0') {
    ++length;
  }
  data[offset++] = static_cast<uint8_t>(length);
  std::memcpy(data + offset, text, length);
  offset += length;
}

bool getText(const uint8_t* data, size_t length, size_t& offset, char* out,
             size_t capacity) noexcept {
  if (offset >= length) {
    return false;
  }
  const size_t text_length = data[offset++];
  if (text_length + 1 > capacity || offset + text_length > length) {
    return false;
  }
  std::memcpy(out, data + offset, text_length);
  out[text_length] = '\0';
  offset += text_length;
  return true;
}

size_t encode(const MqttSettings& settings, uint8_t* out, size_t capacity) noexcept {
  if (out == nullptr || capacity < kBlobSize) {
    return 0;
  }
  out[0] = static_cast<uint8_t>(kBlobMagic & 0xFFu);
  out[1] = static_cast<uint8_t>((kBlobMagic >> 8) & 0xFFu);
  out[2] = static_cast<uint8_t>((kBlobMagic >> 16) & 0xFFu);
  out[3] = static_cast<uint8_t>((kBlobMagic >> 24) & 0xFFu);
  out[4] = static_cast<uint8_t>(kSchemaVersion & 0xFFu);
  out[5] = static_cast<uint8_t>((kSchemaVersion >> 8) & 0xFFu);
  size_t offset = kHeaderSize;
  out[offset++] = settings.enabled ? 1u : 0u;
  putU16(out, offset, settings.port);
  putText(out, offset, settings.host, kHostLength);
  putText(out, offset, settings.username, kUsernameLength);
  putText(out, offset, settings.password, kPasswordLength);
  putText(out, offset, settings.device_id, kDeviceIdLength);
  putText(out, offset, settings.root_topic, kRootTopicLength);
  const size_t payload_size = offset - kHeaderSize;
  out[6] = static_cast<uint8_t>(payload_size & 0xFFu);
  out[7] = static_cast<uint8_t>((payload_size >> 8) & 0xFFu);
  const uint32_t checksum = settings::crc32(out, offset);
  out[offset++] = static_cast<uint8_t>(checksum & 0xFFu);
  out[offset++] = static_cast<uint8_t>((checksum >> 8) & 0xFFu);
  out[offset++] = static_cast<uint8_t>((checksum >> 16) & 0xFFu);
  out[offset++] = static_cast<uint8_t>((checksum >> 24) & 0xFFu);
  return offset;
}

bool decode(const uint8_t* data, size_t length, MqttSettings& out) noexcept {
  if (data == nullptr || length < kHeaderSize + 4) {
    return false;
  }
  const uint32_t magic = static_cast<uint32_t>(data[0]) | (static_cast<uint32_t>(data[1]) << 8) |
                         (static_cast<uint32_t>(data[2]) << 16) |
                         (static_cast<uint32_t>(data[3]) << 24);
  size_t version_offset = 4;
  if (magic != kBlobMagic || getU16(data, version_offset) != kSchemaVersion) {
    return false;
  }
  const size_t payload_size = static_cast<size_t>(data[6]) | (static_cast<size_t>(data[7]) << 8);
  const size_t covered = kHeaderSize + payload_size;
  if (payload_size > kMaxPayloadSize || length < covered + 4) {
    return false;
  }
  const uint32_t expected = settings::crc32(data, covered);
  const size_t checksum_offset = covered;
  const uint32_t actual = static_cast<uint32_t>(data[checksum_offset]) |
                          (static_cast<uint32_t>(data[checksum_offset + 1]) << 8) |
                          (static_cast<uint32_t>(data[checksum_offset + 2]) << 16) |
                          (static_cast<uint32_t>(data[checksum_offset + 3]) << 24);
  if (expected != actual) {
    return false;
  }

  MqttSettings parsed = kDefaults;
  size_t offset = kHeaderSize;
  if (offset >= covered) {
    return false;
  }
  parsed.schema_version = kSchemaVersion;
  parsed.enabled = data[offset++] != 0;
  if (offset + 2 > covered) {
    return false;
  }
  parsed.port = getU16(data, offset);
  if (!getText(data, covered, offset, parsed.host, kHostLength) ||
      !getText(data, covered, offset, parsed.username, kUsernameLength) ||
      !getText(data, covered, offset, parsed.password, kPasswordLength) ||
      !getText(data, covered, offset, parsed.device_id, kDeviceIdLength) ||
      !getText(data, covered, offset, parsed.root_topic, kRootTopicLength)) {
    return false;
  }
  out = parsed;
  return offset == covered;
}

}  // namespace

MqttSettingsManager::MqttSettingsManager(io::SettingsStore& store) noexcept : _store(store) {}

LoadStatus MqttSettingsManager::load() noexcept {
  size_t length = 0;
  const io::StoreReadStatus status = _store.read(_blob, sizeof(_blob), length);
  if (status == io::StoreReadStatus::kNotFound) {
    _settings = kDefaults;
    return LoadStatus::kDefaultsNoData;
  }
  if (status == io::StoreReadStatus::kError) {
    _settings = kDefaults;
    return LoadStatus::kDefaultsReadError;
  }
  MqttSettings parsed = kDefaults;
  if (!decode(_blob, length, parsed)) {
    _settings = kDefaults;
    return LoadStatus::kDefaultsCorrupted;
  }
  if (parsed.schema_version != kSchemaVersion) {
    _settings = kDefaults;
    return LoadStatus::kDefaultsUnsupportedVersion;
  }
  if (!validate(parsed).ok()) {
    _settings = kDefaults;
    return LoadStatus::kDefaultsInvalid;
  }
  _settings = parsed;
  return LoadStatus::kLoaded;
}

ApplyStatus MqttSettingsManager::apply(const MqttSettings& candidate) noexcept {
  const ValidationResult validation = validate(candidate);
  if (!validation.ok()) {
    _last_rejected_field = validation.field;
    return ApplyStatus::kRejected;
  }
  _last_rejected_field = FieldId::kNone;
  if (candidate == _settings) {
    return ApplyStatus::kUnchanged;
  }
  const size_t length = encode(candidate, _blob, sizeof(_blob));
  if (length == 0 || !_store.write(_blob, length)) {
    return ApplyStatus::kSaveFailed;
  }
  _settings = candidate;
  return ApplyStatus::kApplied;
}

bool MqttSettingsManager::persist() noexcept {
  const size_t length = encode(_settings, _blob, sizeof(_blob));
  return length != 0 && _store.write(_blob, length);
}

}  // namespace mqtt
}  // namespace hydro