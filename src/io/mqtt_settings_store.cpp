#include "hydro/io/mqtt_settings_store.hpp"

namespace hydro {
namespace io {
namespace {

constexpr char kKey[] = "settings";

}  // namespace

MqttSettingsStore::MqttSettingsStore(const char* name_space) noexcept
    : _prefs(), _namespace_name(name_space), _opened(false) {}

bool MqttSettingsStore::begin(bool read_only) {
  if (_opened) {
    return true;
  }
  _opened = _prefs.begin(_namespace_name, read_only);
  return _opened;
}

StoreReadStatus MqttSettingsStore::read(uint8_t* out, size_t capacity, size_t& out_length) {
  out_length = 0;
  if (!_opened || out == nullptr) {
    return StoreReadStatus::kError;
  }
  const size_t stored = _prefs.getBytesLength(kKey);
  if (stored == 0) {
    return StoreReadStatus::kNotFound;
  }
  if (stored > capacity) {
    return StoreReadStatus::kError;
  }
  const size_t read_bytes = _prefs.getBytes(kKey, out, stored);
  if (read_bytes != stored) {
    return StoreReadStatus::kError;
  }
  out_length = read_bytes;
  return StoreReadStatus::kOk;
}

bool MqttSettingsStore::write(const uint8_t* data, size_t length) {
  if (!_opened || data == nullptr || length == 0) {
    return false;
  }
  return _prefs.putBytes(kKey, data, length) == length;
}

bool MqttSettingsStore::erase() {
  return _opened && _prefs.remove(kKey);
}

}  // namespace io
}  // namespace hydro