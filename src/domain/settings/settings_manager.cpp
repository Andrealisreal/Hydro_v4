#include "hydro/settings/settings_manager.hpp"

namespace hydro {
namespace settings {

SettingsManager::SettingsManager(io::SettingsStore& store) noexcept : _store(store) {}

LoadStatus SettingsManager::load() noexcept {
  size_t length = 0;
  const io::StoreReadStatus read_status = _store.read(_blob, sizeof(_blob), length);

  if (read_status == io::StoreReadStatus::kNotFound) {
    _settings = kDefaults;
    _load_status = LoadStatus::kDefaultsNoData;
    return _load_status;
  }
  if (read_status == io::StoreReadStatus::kError) {
    // Неисправность хранилища не должна оставлять установку без настроек:
    // работаем на значениях по умолчанию и сообщаем об этом наверх.
    _settings = kDefaults;
    _load_status = LoadStatus::kDefaultsReadError;
    return _load_status;
  }

  Settings parsed = kDefaults;
  const DecodeStatus decode_status = decode(_blob, length, parsed);
  if (decode_status == DecodeStatus::kUnsupportedVersion) {
    _settings = kDefaults;
    _load_status = LoadStatus::kDefaultsUnsupportedVersion;
    return _load_status;
  }
  if (decode_status != DecodeStatus::kOk) {
    _settings = kDefaults;
    _load_status = LoadStatus::kDefaultsCorrupted;
    return _load_status;
  }

  const ValidationResult validation = validate(parsed);
  if (!validation.ok()) {
    _settings = kDefaults;
    _last_rejected_field = validation.field;
    _load_status = LoadStatus::kDefaultsInvalid;
    return _load_status;
  }

  _settings = parsed;
  _load_status = LoadStatus::kLoaded;
  return _load_status;
}

ApplyStatus SettingsManager::apply(const Settings& candidate) noexcept {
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
  if (length == 0) {
    return ApplyStatus::kSaveFailed;
  }
  if (!_store.write(_blob, length)) {
    return ApplyStatus::kSaveFailed;
  }

  _settings = candidate;
  return ApplyStatus::kApplied;
}

bool SettingsManager::persist() noexcept {
  const size_t length = encode(_settings, _blob, sizeof(_blob));
  if (length == 0) {
    return false;
  }
  return _store.write(_blob, length);
}

}  // namespace settings
}  // namespace hydro