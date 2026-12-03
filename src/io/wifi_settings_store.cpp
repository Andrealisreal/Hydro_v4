#include "hydro/io/wifi_settings_store.hpp"

#include <cstring>

namespace hydro {
namespace io {
namespace {

constexpr char kKey[] = "config";

}  // namespace

PreferencesWifiSettingsStore::PreferencesWifiSettingsStore(const char* name_space) noexcept
    : _prefs(), _namespace_name(name_space), _opened(false) {}

bool PreferencesWifiSettingsStore::begin(bool read_only) {
  if (_opened) {
    return true;
  }
  _opened = _prefs.begin(_namespace_name, read_only);
  return _opened;
}

WifiStoreReadStatus PreferencesWifiSettingsStore::read(net::WifiSettings& out) {
  if (!_opened) {
    return WifiStoreReadStatus::kError;
  }
  const size_t length = _prefs.getBytesLength(kKey);
  if (length == 0) {
    return WifiStoreReadStatus::kNotFound;
  }
  if (length != net::kWifiSettingsEncodedSize) {
    return WifiStoreReadStatus::kError;
  }
  uint8_t encoded[net::kWifiSettingsEncodedSize] = {};
  if (_prefs.getBytes(kKey, encoded, sizeof(encoded)) != sizeof(encoded)) {
    return WifiStoreReadStatus::kError;
  }
  return net::decodeWifiSettings(encoded, sizeof(encoded), out) == net::WifiDecodeStatus::kOk
             ? WifiStoreReadStatus::kOk
             : WifiStoreReadStatus::kError;
}

bool PreferencesWifiSettingsStore::write(const net::WifiSettings& settings) {
  if (!_opened) {
    return false;
  }
  uint8_t encoded[net::kWifiSettingsEncodedSize] = {};
  const size_t length = net::encodeWifiSettings(settings, encoded, sizeof(encoded));
  return length == sizeof(encoded) && _prefs.putBytes(kKey, encoded, length) == length;
}

bool PreferencesWifiSettingsStore::erase() {
  if (!_opened) {
    return false;
  }
  _prefs.remove(kKey);
  return true;
}

}  // namespace io
}  // namespace hydro