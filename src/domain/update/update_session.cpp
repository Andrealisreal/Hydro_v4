#include "hydro/update/update_session.hpp"

#include <cstring>

namespace hydro {
namespace update {
namespace {

bool isDigitString(const char* value, size_t length) noexcept {
  if (value == nullptr || length != kPinLength) {
    return false;
  }
  for (size_t index = 0; index < length; ++index) {
    if (value[index] < '0' || value[index] > '9') {
      return false;
    }
  }
  return true;
}

void clearText(char* value, size_t capacity) noexcept {
  if (value != nullptr && capacity > 0) {
    std::memset(value, 0, capacity);
  }
}

bool equalText(const char* left, const char* right, size_t capacity) noexcept {
  if (left == nullptr || right == nullptr) {
    return false;
  }
  return std::strncmp(left, right, capacity) == 0;
}

bool parseVersion(const char* value, uint32_t& major, uint32_t& minor, uint32_t& patch) noexcept {
  if (value == nullptr || value[0] == '\0') {
    return false;
  }
  uint32_t* parts[3] = {&major, &minor, &patch};
  uint8_t part = 0;
  uint32_t number = 0;
  bool has_digit = false;
  bool leading_zero = false;
  for (size_t index = 0;; ++index) {
    const char current = value[index];
    if (current >= '0' && current <= '9') {
      if (!has_digit && current == '0') {
        leading_zero = true;
      } else if (leading_zero) {
        return false;
      }
      has_digit = true;
      const uint32_t digit = static_cast<uint32_t>(current - '0');
      if (number > (0xFFFFFFFFu - digit) / 10u) {
        return false;
      }
      number = number * 10u + digit;
      continue;
    }
    if ((current == '.' || current == '\0') && has_digit && part < 3) {
      *parts[part] = number;
      ++part;
      number = 0;
      has_digit = false;
      leading_zero = false;
      if (current == '\0') {
        return part == 3;
      }
      continue;
    }
    return false;
  }
}

bool isHexHash(const char* value) noexcept {
  if (value == nullptr || std::strlen(value) != 64U) {
    return false;
  }
  for (size_t index = 0; index < 64U; ++index) {
    const char current = value[index];
    const bool digit = current >= '0' && current <= '9';
    const bool lower = current >= 'a' && current <= 'f';
    const bool upper = current >= 'A' && current <= 'F';
    if (!digit && !lower && !upper) {
      return false;
    }
  }
  return true;
}

bool hasText(const char* value) noexcept {
  return value != nullptr && value[0] != '\0';
}

int compareVersion(const char* left, const char* right) noexcept {
  uint32_t left_major = 0;
  uint32_t left_minor = 0;
  uint32_t left_patch = 0;
  uint32_t right_major = 0;
  uint32_t right_minor = 0;
  uint32_t right_patch = 0;
  if (!parseVersion(left, left_major, left_minor, left_patch) ||
      !parseVersion(right, right_major, right_minor, right_patch)) {
    return 0;
  }
  if (left_major != right_major) {
    return left_major < right_major ? -1 : 1;
  }
  if (left_minor != right_minor) {
    return left_minor < right_minor ? -1 : 1;
  }
  if (left_patch != right_patch) {
    return left_patch < right_patch ? -1 : 1;
  }
  return 0;
}

void writeToken(char* destination, size_t capacity, const uint8_t* bytes, size_t length) noexcept {
  static const char kHex[] = "0123456789abcdef";
  if (destination == nullptr || capacity < (length * 2U + 1U)) {
    return;
  }
  for (size_t index = 0; index < length; ++index) {
    destination[index * 2U] = kHex[(bytes[index] >> 4U) & 0x0FU];
    destination[index * 2U + 1U] = kHex[bytes[index] & 0x0FU];
  }
  destination[length * 2U] = '\0';
}

}  // namespace

PinAuthenticator::PinAuthenticator(PinCredentialVerifier& verifier,
                                   PinSecurityStore& store) noexcept
    : _verifier(verifier), _store(store), _state{0, false, 0, 0}, _loaded(false) {}

bool PinAuthenticator::ensureLoaded() noexcept {
  if (_loaded) {
    return true;
  }
  PinSecurityState loaded = {0, false, 0, 0};
  if (!_store.load(loaded)) {
    return false;
  }
  if (loaded.failed_attempts > kLongLockFailureCount ||
      (loaded.locked && loaded.lock_duration_ms == 0)) {
    loaded = PinSecurityState{0, false, 0, 0};
  }
  _state = loaded;
  _loaded = true;
  return true;
}

bool PinAuthenticator::isLocked(uint32_t now_ms) const noexcept {
  if (!_state.locked) {
    return false;
  }
  return static_cast<uint32_t>(now_ms - _state.lock_started_ms) < _state.lock_duration_ms;
}

void PinAuthenticator::clearLock() noexcept {
  _state.locked = false;
  _state.lock_started_ms = 0;
  _state.lock_duration_ms = 0;
}

PinAuthStatus PinAuthenticator::authenticate(const char* pin, size_t length,
                                             uint32_t now_ms) noexcept {
  if (!ensureLoaded()) {
    return PinAuthStatus::kStorageError;
  }
  if (!isDigitString(pin, length)) {
    return PinAuthStatus::kInvalidFormat;
  }
  if (isLocked(now_ms)) {
    return PinAuthStatus::kLocked;
  }
  if (_state.locked) {
    clearLock();
    if (!_store.save(_state)) {
      return PinAuthStatus::kStorageError;
    }
  }
  if (_verifier.verify(pin, length)) {
    _state = PinSecurityState{0, false, 0, 0};
    return _store.save(_state) ? PinAuthStatus::kAccepted : PinAuthStatus::kStorageError;
  }

  if (_state.failed_attempts < kLongLockFailureCount) {
    ++_state.failed_attempts;
  }
  if (_state.failed_attempts >= kLongLockFailureCount) {
    _state.locked = true;
    _state.lock_started_ms = now_ms;
    _state.lock_duration_ms = kLongLockMs;
  } else if ((_state.failed_attempts % kShortLockFailureCount) == 0U) {
    _state.locked = true;
    _state.lock_started_ms = now_ms;
    _state.lock_duration_ms = kShortLockMs;
  }
  return _store.save(_state) ? PinAuthStatus::kWrongPin : PinAuthStatus::kStorageError;
}

CompatibilityStatus checkCompatibility(const UpdateManifest& manifest,
                                       const ControllerIdentity& current) noexcept {
  uint32_t ignored_major = 0;
  uint32_t ignored_minor = 0;
  uint32_t ignored_patch = 0;
  if (!parseVersion(manifest.firmware_version, ignored_major, ignored_minor, ignored_patch) ||
      !parseVersion(manifest.web_version, ignored_major, ignored_minor, ignored_patch) ||
      !parseVersion(current.firmware_version, ignored_major, ignored_minor, ignored_patch) ||
      (manifest.min_allowed_firmware_version[0] != '\0' &&
       !parseVersion(manifest.min_allowed_firmware_version, ignored_major, ignored_minor,
                     ignored_patch))) {
    return CompatibilityStatus::kInvalidVersion;
  }
  if (!hasText(manifest.model) || !hasText(manifest.hardware_revision) ||
      !hasText(manifest.release_tag) || !isHexHash(manifest.sha256) || manifest.image_size == 0 ||
      manifest.canonical_json[0] == '\0' || manifest.signature_base64[0] == '\0') {
    return CompatibilityStatus::kInvalidVersion;
  }
  if (!equalText(manifest.model, current.model, kUpdateModelLength)) {
    return CompatibilityStatus::kModelMismatch;
  }
  if (!equalText(manifest.hardware_revision, current.hardware_revision,
                 kUpdateHardwareRevisionLength)) {
    return CompatibilityStatus::kHardwareMismatch;
  }
  if (manifest.update_protocol_version != current.update_protocol_version) {
    return CompatibilityStatus::kProtocolMismatch;
  }
  if (compareVersion(manifest.firmware_version, current.firmware_version) <= 0) {
    return CompatibilityStatus::kDowngradeBlocked;
  }
  if (manifest.min_allowed_firmware_version[0] != '\0' &&
      compareVersion(current.firmware_version, manifest.min_allowed_firmware_version) < 0) {
    return CompatibilityStatus::kBelowMinimumVersion;
  }
  return CompatibilityStatus::kCompatible;
}

UpdateSession::UpdateSession(PinAuthenticator& pin, NonceSource& nonce, PackageVerifier& verifier,
                             ImageSink& sink, UpdateSafety& safety) noexcept
    : _pin(pin),
      _nonce(nonce),
      _verifier(verifier),
      _sink(sink),
      _safety(safety),
      _state(SessionState::kIdle),
      _manifest{},
      _info{},
      _received_bytes(0),
      _session_active(false) {}

bool UpdateSession::hasSession() const noexcept {
  return _session_active;
}

bool UpdateSession::matches(const char* session_id) const noexcept {
  return session_id != nullptr && hasSession() &&
         std::strncmp(session_id, _info.session_id, kSessionTokenLength) == 0;
}

bool UpdateSession::expired(uint32_t now_ms) const noexcept {
  return hasSession() &&
         static_cast<uint32_t>(now_ms - (_info.expires_at_ms - kSessionTtlMs)) >= kSessionTtlMs;
}

void UpdateSession::expire() noexcept {
  _sink.abort();
  reset();
  _state = SessionState::kFailed;
}

void UpdateSession::reset() noexcept {
  clearText(_info.session_id, sizeof(_info.session_id));
  clearText(_info.nonce, sizeof(_info.nonce));
  clearText(reinterpret_cast<char*>(&_manifest), sizeof(_manifest));
  _received_bytes = 0;
  _session_active = false;
}

SessionOpenStatus UpdateSession::open(const char* pin, size_t pin_length, uint32_t now_ms,
                                      const UpdateManifest& manifest,
                                      const ControllerIdentity& current, uint32_t max_image_size,
                                      SessionInfo& out) noexcept {
  if (hasSession() && !expired(now_ms)) {
    return SessionOpenStatus::kBusy;
  }
  if (hasSession()) {
    expire();
  }
  const PinAuthStatus pin_status = _pin.authenticate(pin, pin_length, now_ms);
  if (pin_status == PinAuthStatus::kLocked) {
    return SessionOpenStatus::kPinLocked;
  }
  if (pin_status == PinAuthStatus::kStorageError) {
    return SessionOpenStatus::kPinStorageError;
  }
  if (pin_status != PinAuthStatus::kAccepted) {
    return SessionOpenStatus::kPinRejected;
  }
  if (manifest.image_size == 0 || manifest.image_size > max_image_size) {
    return SessionOpenStatus::kImageTooLarge;
  }
  if (checkCompatibility(manifest, current) != CompatibilityStatus::kCompatible) {
    return SessionOpenStatus::kCompatibilityRejected;
  }
  if (!_verifier.keyConfigured()) {
    return SessionOpenStatus::kKeyNotConfigured;
  }
  if (!_verifier.verifyManifest(manifest)) {
    return SessionOpenStatus::kSignatureInvalid;
  }
  if (!_nonce.fill(reinterpret_cast<uint8_t*>(_info.session_id), 16) ||
      !_nonce.fill(reinterpret_cast<uint8_t*>(_info.nonce), 16)) {
    return SessionOpenStatus::kStorageError;
  }
  uint8_t session_bytes[16];
  std::memcpy(session_bytes, _info.session_id, sizeof(session_bytes));
  uint8_t nonce_bytes[16];
  std::memcpy(nonce_bytes, _info.nonce, sizeof(nonce_bytes));
  writeToken(_info.session_id, sizeof(_info.session_id), session_bytes, sizeof(session_bytes));
  writeToken(_info.nonce, sizeof(_info.nonce), nonce_bytes, sizeof(nonce_bytes));
  _info.expires_at_ms = now_ms + kSessionTtlMs;
  _info.expected_size = manifest.image_size;
  if (!_sink.begin(manifest.image_size)) {
    reset();
    _state = SessionState::kFailed;
    return SessionOpenStatus::kStorageError;
  }
  _manifest = manifest;
  _received_bytes = 0;
  _session_active = true;
  _state = SessionState::kReceiving;
  out = _info;
  return SessionOpenStatus::kAccepted;
}

ImageWriteStatus UpdateSession::write(const char* session_id, uint32_t now_ms, const uint8_t* data,
                                      size_t length) noexcept {
  if (!hasSession()) {
    return ImageWriteStatus::kNoSession;
  }
  if (!matches(session_id)) {
    return ImageWriteStatus::kWrongSession;
  }
  if (expired(now_ms)) {
    expire();
    return ImageWriteStatus::kExpired;
  }
  if (data == nullptr || length == 0 ||
      length > static_cast<size_t>(_manifest.image_size - _received_bytes)) {
    return ImageWriteStatus::kTooLarge;
  }
  if (!_sink.write(data, length)) {
    _sink.abort();
    reset();
    _state = SessionState::kFailed;
    return ImageWriteStatus::kStorageError;
  }
  _received_bytes += static_cast<uint32_t>(length);
  if (_received_bytes == _manifest.image_size) {
    char actual_hash[kUpdateHashLength] = {};
    if (!_sink.finish(actual_hash, sizeof(actual_hash))) {
      _sink.abort();
      reset();
      _state = SessionState::kFailed;
      return ImageWriteStatus::kStorageError;
    }
    if (!_verifier.verifyImageHash(_manifest.sha256, actual_hash)) {
      _sink.abort();
      reset();
      _state = SessionState::kFailed;
      return ImageWriteStatus::kHashMismatch;
    }
    _state = SessionState::kReady;
  }
  return ImageWriteStatus::kAccepted;
}

bool UpdateSession::status(const char* session_id, uint32_t now_ms, UpdateStatus& out) noexcept {
  if (!matches(session_id)) {
    return false;
  }
  if (expired(now_ms)) {
    expire();
    return false;
  }
  out.state = _state;
  out.received_bytes = _received_bytes;
  out.expected_bytes = _manifest.image_size;
  out.expires_at_ms = _info.expires_at_ms;
  return true;
}

CommitStatus UpdateSession::commit(const char* session_id, uint32_t now_ms) noexcept {
  if (!hasSession()) {
    return CommitStatus::kNoSession;
  }
  if (!matches(session_id)) {
    return CommitStatus::kWrongSession;
  }
  if (expired(now_ms)) {
    expire();
    return CommitStatus::kExpired;
  }
  if (_state != SessionState::kReady && _state != SessionState::kWaitingForSafeState) {
    return CommitStatus::kNotReady;
  }
  if (_safety.lowLevelLatched()) {
    return CommitStatus::kLowLevelLatched;
  }
  if (_safety.serviceModeActive()) {
    return CommitStatus::kServiceActive;
  }
  if (!_safety.loadsAreSafe()) {
    _state = SessionState::kWaitingForSafeState;
    return CommitStatus::kWaitingForSafeState;
  }
  if (!_sink.activate()) {
    _sink.abort();
    _state = SessionState::kFailed;
    _session_active = false;
    return CommitStatus::kActivationFailed;
  }
  _state = SessionState::kCommitted;
  _session_active = false;
  return CommitStatus::kCommitted;
}

bool UpdateSession::cancel(const char* session_id) noexcept {
  if (!matches(session_id)) {
    return false;
  }
  _sink.abort();
  reset();
  _state = SessionState::kIdle;
  return true;
}

}  // namespace update
}  // namespace hydro