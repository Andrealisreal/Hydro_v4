#include "hydro/io/preferences_settings_store.hpp"

namespace hydro {
namespace io {

PreferencesSettingsStore::PreferencesSettingsStore(const char* name_space) noexcept
    : _prefs(), _namespace_name(name_space), _opened(false) {
  // Раздел запоминается, открытие выполняется в begin(): статический объект
  // не должен обращаться к NVS до инициализации Arduino.
}

bool PreferencesSettingsStore::begin(bool read_only) {
  if (_opened) {
    return true;
  }
  _opened = _prefs.begin(_namespace_name, read_only);
  return _opened;
}

StoreReadStatus PreferencesSettingsStore::read(uint8_t* out, size_t capacity, size_t& out_length) {
  out_length = 0;
  if (!_opened || out == nullptr) {
    return StoreReadStatus::kError;
  }

  const size_t stored = _prefs.getBytesLength(store_defaults::kKey);
  if (stored == 0) {
    return StoreReadStatus::kNotFound;
  }
  if (stored > capacity) {
    // Блок больше буфера — неисправность, а не «данных нет».
    return StoreReadStatus::kError;
  }

  const size_t read_bytes = _prefs.getBytes(store_defaults::kKey, out, stored);
  if (read_bytes != stored) {
    return StoreReadStatus::kError;
  }

  out_length = read_bytes;
  return StoreReadStatus::kOk;
}

bool PreferencesSettingsStore::write(const uint8_t* data, size_t length) {
  if (!_opened || data == nullptr || length == 0) {
    return false;
  }
  return _prefs.putBytes(store_defaults::kKey, data, length) == length;
}

bool PreferencesSettingsStore::erase() {
  if (!_opened) {
    return false;
  }
  _prefs.remove(store_defaults::kKey);
  return true;
}

}  // namespace io
}  // namespace hydro