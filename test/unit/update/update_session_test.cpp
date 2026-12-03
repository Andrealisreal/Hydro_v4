#include "hydro/update/update_session.hpp"

#include <cstring>
#include <limits>
#include <string>
#include <vector>

#include "test_framework.h"

namespace {

using hydro::update::CommitStatus;
using hydro::update::CompatibilityStatus;
using hydro::update::ControllerIdentity;
using hydro::update::ImageSink;
using hydro::update::ImageWriteStatus;
using hydro::update::NonceSource;
using hydro::update::PackageVerifier;
using hydro::update::PinAuthStatus;
using hydro::update::PinCredentialVerifier;
using hydro::update::PinSecurityState;
using hydro::update::PinSecurityStore;
using hydro::update::SessionInfo;
using hydro::update::SessionOpenStatus;
using hydro::update::SessionState;
using hydro::update::UpdateManifest;
using hydro::update::UpdateSafety;
using hydro::update::UpdateSession;

struct FakePinStore final : PinSecurityStore {
  PinSecurityState state = {0, false, 0, 0};
  bool load_ok = true;
  bool save_ok = true;
  int saves = 0;

  bool load(PinSecurityState& out) noexcept override {
    if (!load_ok) {
      return false;
    }
    out = state;
    return true;
  }

  bool save(const PinSecurityState& value) noexcept override {
    ++saves;
    if (!save_ok) {
      return false;
    }
    state = value;
    return true;
  }
};

struct FakePinVerifier final : PinCredentialVerifier {
  bool verify(const char* pin, size_t length) noexcept override {
    return length == 6 && std::strncmp(pin, "123456", length) == 0;
  }
};

struct FakeNonce final : NonceSource {
  uint8_t next = 1;

  bool fill(uint8_t* out, size_t length) noexcept override {
    for (size_t index = 0; index < length; ++index) {
      out[index] = next++;
    }
    return true;
  }
};

struct FakeVerifier final : PackageVerifier {
  bool manifest_ok = true;
  bool hash_ok = true;
  bool key_configured = true;
  std::string expected_hash;
  std::string actual_hash;

  bool keyConfigured() const noexcept override { return key_configured; }
  bool verifyManifest(const UpdateManifest&) noexcept override { return manifest_ok; }

  bool verifyImageHash(const char* expected, const char* actual) noexcept override {
    expected_hash = expected;
    actual_hash = actual;
    return hash_ok;
  }
};

struct FakeSink final : ImageSink {
  bool begin_ok = true;
  bool write_ok = true;
  bool finish_ok = true;
  bool activate_ok = true;
  bool activated = false;
  bool aborted = false;
  uint32_t expected_size = 0;
  std::vector<uint8_t> image;

  uint32_t maxImageSize() const noexcept override { return 1024; }

  bool begin(uint32_t size) noexcept override {
    expected_size = size;
    image.clear();
    return begin_ok;
  }

  bool write(const uint8_t* data, size_t length) noexcept override {
    if (!write_ok || data == nullptr) {
      return false;
    }
    image.insert(image.end(), data, data + length);
    return true;
  }

  bool finish(char* out_sha256, size_t capacity) noexcept override {
    if (!finish_ok || capacity < 65) {
      return false;
    }
    std::strncpy(out_sha256, "hash", capacity);
    return true;
  }

  bool activate() noexcept override {
    activated = activate_ok;
    return activate_ok;
  }

  void abort() noexcept override { aborted = true; }
};

struct FakeSafety final : UpdateSafety {
  bool low_level_latched = false;
  bool loads_safe = true;
  bool service_active = false;

  bool lowLevelLatched() const noexcept override { return low_level_latched; }
  bool loadsAreSafe() const noexcept override { return loads_safe; }
  bool serviceModeActive() const noexcept override { return service_active; }
};

void copy(char* destination, size_t capacity, const char* value) {
  std::strncpy(destination, value, capacity - 1);
  destination[capacity - 1] = '\0';
}

ControllerIdentity currentIdentity() {
  ControllerIdentity current{};
  copy(current.model, sizeof(current.model), "Piranha ESP32 v2");
  copy(current.hardware_revision, sizeof(current.hardware_revision), "v2");
  copy(current.firmware_version, sizeof(current.firmware_version), "0.1.1");
  current.update_protocol_version = 1;
  return current;
}

UpdateManifest validManifest() {
  UpdateManifest manifest{};
  copy(manifest.model, sizeof(manifest.model), "Piranha ESP32 v2");
  copy(manifest.hardware_revision, sizeof(manifest.hardware_revision), "v2");
  copy(manifest.firmware_version, sizeof(manifest.firmware_version), "0.1.2");
  copy(manifest.web_version, sizeof(manifest.web_version), "0.2.1");
  copy(manifest.release_tag, sizeof(manifest.release_tag), "controller-v0.1.2");
  copy(manifest.min_allowed_firmware_version, sizeof(manifest.min_allowed_firmware_version),
       "0.1.0");
  copy(manifest.sha256, sizeof(manifest.sha256),
       "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa");
  copy(manifest.canonical_json, sizeof(manifest.canonical_json), "canonical-manifest");
  copy(manifest.signature_base64, sizeof(manifest.signature_base64), "signature");
  manifest.image_size = 4;
  manifest.update_protocol_version = 1;
  return manifest;
}

}  // namespace

HYDRO_TEST(UpdatePin, rejects_format_without_changing_counter) {
  FakePinStore store;
  FakePinVerifier verifier;
  hydro::update::PinAuthenticator authenticator(verifier, store);

  HYDRO_CHECK_EQ(authenticator.authenticate("12a456", 6, 0), PinAuthStatus::kInvalidFormat);
  HYDRO_CHECK_EQ(store.state.failed_attempts, 0);
  HYDRO_CHECK_EQ(authenticator.authenticate("123456", 5, 1), PinAuthStatus::kInvalidFormat);
}

HYDRO_TEST(UpdatePin, locks_after_three_failures_and_accepts_after_expiry) {
  FakePinStore store;
  FakePinVerifier verifier;
  hydro::update::PinAuthenticator authenticator(verifier, store);

  HYDRO_CHECK_EQ(authenticator.authenticate("000000", 6, 100), PinAuthStatus::kWrongPin);
  HYDRO_CHECK_EQ(authenticator.authenticate("000000", 6, 101), PinAuthStatus::kWrongPin);
  HYDRO_CHECK_EQ(authenticator.authenticate("000000", 6, 102), PinAuthStatus::kWrongPin);
  HYDRO_CHECK_EQ(authenticator.authenticate("123456", 6, 102 + 59999), PinAuthStatus::kLocked);
  HYDRO_CHECK_EQ(authenticator.authenticate("123456", 6, 102 + 60000), PinAuthStatus::kAccepted);
  HYDRO_CHECK_EQ(store.state.failed_attempts, 0);
  HYDRO_CHECK(!store.state.locked);
}

HYDRO_TEST(UpdatePin, reaches_long_lock_after_ten_failures) {
  FakePinStore store;
  store.state.failed_attempts = 9;
  FakePinVerifier verifier;
  hydro::update::PinAuthenticator authenticator(verifier, store);

  HYDRO_CHECK_EQ(authenticator.authenticate("000000", 6, 5000), PinAuthStatus::kWrongPin);
  HYDRO_CHECK_EQ(store.state.failed_attempts, 10);
  HYDRO_CHECK(store.state.locked);
  HYDRO_CHECK_EQ(store.state.lock_duration_ms, hydro::update::kLongLockMs);
  HYDRO_CHECK_EQ(authenticator.authenticate("123456", 6, 5000 + hydro::update::kLongLockMs - 1),
                 PinAuthStatus::kLocked);
}

HYDRO_TEST(UpdatePin, lock_timer_handles_millis_wraparound) {
  FakePinStore store;
  store.state.failed_attempts = 2;
  FakePinVerifier verifier;
  hydro::update::PinAuthenticator authenticator(verifier, store);
  const uint32_t start = std::numeric_limits<uint32_t>::max() - 10U;

  HYDRO_CHECK_EQ(authenticator.authenticate("000000", 6, start), PinAuthStatus::kWrongPin);
  HYDRO_CHECK_EQ(authenticator.authenticate("123456", 6, 20U), PinAuthStatus::kLocked);
  HYDRO_CHECK_EQ(authenticator.authenticate("123456", 6, start + hydro::update::kShortLockMs),
                 PinAuthStatus::kAccepted);
}

HYDRO_TEST(UpdateCompatibility, checks_model_hardware_protocol_and_versions) {
  const UpdateManifest manifest = validManifest();
  const ControllerIdentity current = currentIdentity();
  HYDRO_CHECK_EQ(hydro::update::checkCompatibility(manifest, current),
                 CompatibilityStatus::kCompatible);

  UpdateManifest changed = manifest;
  copy(changed.model, sizeof(changed.model), "Other board");
  HYDRO_CHECK_EQ(hydro::update::checkCompatibility(changed, current),
                 CompatibilityStatus::kModelMismatch);

  changed = manifest;
  copy(changed.firmware_version, sizeof(changed.firmware_version), "0.1.0");
  HYDRO_CHECK_EQ(hydro::update::checkCompatibility(changed, current),
                 CompatibilityStatus::kDowngradeBlocked);

  changed = manifest;
  copy(changed.min_allowed_firmware_version, sizeof(changed.min_allowed_firmware_version), "0.1.2");
  HYDRO_CHECK_EQ(hydro::update::checkCompatibility(changed, current),
                 CompatibilityStatus::kBelowMinimumVersion);

  changed = manifest;
  changed.update_protocol_version = 2;
  HYDRO_CHECK_EQ(hydro::update::checkCompatibility(changed, current),
                 CompatibilityStatus::kProtocolMismatch);

  changed = manifest;
  copy(changed.firmware_version, sizeof(changed.firmware_version), "0.01.2");
  HYDRO_CHECK_EQ(hydro::update::checkCompatibility(changed, current),
                 CompatibilityStatus::kInvalidVersion);

  changed = manifest;
  changed.canonical_json[0] = '\0';
  HYDRO_CHECK_EQ(hydro::update::checkCompatibility(changed, current),
                 CompatibilityStatus::kInvalidVersion);
}

HYDRO_TEST(UpdateCapability, rollback_is_not_advertised_before_boot_validation) {
  HYDRO_CHECK(!hydro::update::kRollbackSupported);
}

HYDRO_TEST(UpdateCapability, imageWriteStatusCodes_matchHttpContract) {
  HYDRO_CHECK_EQ(static_cast<unsigned>(ImageWriteStatus::kAccepted), 0U);
  HYDRO_CHECK_EQ(static_cast<unsigned>(ImageWriteStatus::kTooLarge), 4U);
  HYDRO_CHECK_EQ(static_cast<unsigned>(ImageWriteStatus::kStorageError), 5U);
  HYDRO_CHECK_EQ(static_cast<unsigned>(ImageWriteStatus::kHashMismatch), 6U);
  HYDRO_CHECK_EQ(static_cast<unsigned>(ImageWriteStatus::kTransportAborted), 7U);
}

HYDRO_TEST(UpdateSession, opens_streams_and_commits_only_after_safe_state) {
  FakePinStore pin_store;
  FakePinVerifier pin_verifier;
  FakeNonce nonce;
  FakeVerifier verifier;
  FakeSink sink;
  FakeSafety safety;
  hydro::update::PinAuthenticator authenticator(pin_verifier, pin_store);
  UpdateSession session(authenticator, nonce, verifier, sink, safety);
  SessionInfo info{};
  const UpdateManifest manifest = validManifest();
  HYDRO_CHECK_EQ(session.open("123456", 6, 100, manifest, currentIdentity(), 100, info),
                 SessionOpenStatus::kAccepted);
  HYDRO_CHECK_EQ(session.state(), SessionState::kReceiving);
  const uint8_t first[] = {1, 2};
  const uint8_t second[] = {3, 4};
  // A caller with a different token cannot write or cancel the session.
  HYDRO_CHECK(!session.cancel("wrong-session"));
  HYDRO_CHECK_EQ(session.write("wrong-session", 101, first, sizeof(first)),
                 ImageWriteStatus::kWrongSession);
  HYDRO_CHECK_EQ(session.write(info.session_id, 101, first, sizeof(first)),
                 ImageWriteStatus::kAccepted);
  HYDRO_CHECK_EQ(session.write(info.session_id, 102, second, sizeof(second)),
                 ImageWriteStatus::kAccepted);
  HYDRO_CHECK_EQ(session.state(), SessionState::kReady);
  HYDRO_CHECK(session.cancel(info.session_id));
  HYDRO_CHECK_EQ(session.open("123456", 6, 200, manifest, currentIdentity(), 100, info),
                 SessionOpenStatus::kAccepted);
}

HYDRO_TEST(UpdateSession, rejects_signature_and_image_size_before_writing) {
  FakePinStore pin_store;
  FakePinVerifier pin_verifier;
  FakeNonce nonce;
  FakeVerifier verifier;
  FakeSink sink;
  FakeSafety safety;
  hydro::update::PinAuthenticator authenticator(pin_verifier, pin_store);
  UpdateSession session(authenticator, nonce, verifier, sink, safety);
  UpdateManifest manifest = validManifest();
  SessionInfo info{};

  verifier.manifest_ok = false;
  HYDRO_CHECK_EQ(session.open("123456", 6, 0, manifest, currentIdentity(), 100, info),
                 SessionOpenStatus::kSignatureInvalid);
  verifier.manifest_ok = true;
  manifest.image_size = 101;
  HYDRO_CHECK_EQ(session.open("123456", 6, 1, manifest, currentIdentity(), 100, info),
                 SessionOpenStatus::kImageTooLarge);
}

HYDRO_TEST(UpdateSession, missingProductionKey_isRejectedExplicitly) {
  FakePinStore pin_store;
  FakePinVerifier pin_verifier;
  FakeNonce nonce;
  FakeVerifier verifier;
  verifier.key_configured = false;
  FakeSink sink;
  FakeSafety safety;
  hydro::update::PinAuthenticator authenticator(pin_verifier, pin_store);
  UpdateSession session(authenticator, nonce, verifier, sink, safety);
  const UpdateManifest manifest = validManifest();
  SessionInfo info{};

  HYDRO_CHECK_EQ(session.open("123456", 6, 0, manifest, currentIdentity(), 100, info),
                 SessionOpenStatus::kKeyNotConfigured);
}

HYDRO_TEST(UpdateSession, hash_failure_aborts_and_expiry_invalidates_session) {
  FakePinStore pin_store;
  FakePinVerifier pin_verifier;
  FakeNonce nonce;
  FakeVerifier verifier;
  FakeSink sink;
  FakeSafety safety;
  hydro::update::PinAuthenticator authenticator(pin_verifier, pin_store);
  UpdateSession session(authenticator, nonce, verifier, sink, safety);
  const UpdateManifest manifest = validManifest();
  SessionInfo info{};

  HYDRO_CHECK_EQ(session.open("123456", 6, 0, manifest, currentIdentity(), 100, info),
                 SessionOpenStatus::kAccepted);
  verifier.hash_ok = false;
  const uint8_t bytes[] = {1, 2, 3, 4};
  HYDRO_CHECK_EQ(session.write(info.session_id, 1, bytes, sizeof(bytes)),
                 ImageWriteStatus::kHashMismatch);
  HYDRO_CHECK(sink.aborted);
  HYDRO_CHECK_EQ(session.state(), SessionState::kFailed);

  verifier.hash_ok = true;
  HYDRO_CHECK_EQ(session.open("123456", 6, 100, manifest, currentIdentity(), 100, info),
                 SessionOpenStatus::kAccepted);
  HYDRO_CHECK_EQ(session.write(info.session_id, 100 + hydro::update::kSessionTtlMs, bytes, 1),
                 ImageWriteStatus::kExpired);
}

HYDRO_TEST(UpdateSession, low_level_latch_never_activates_image) {
  FakePinStore pin_store;
  FakePinVerifier pin_verifier;
  FakeNonce nonce;
  FakeVerifier verifier;
  FakeSink sink;
  FakeSafety safety;
  safety.low_level_latched = true;
  hydro::update::PinAuthenticator authenticator(pin_verifier, pin_store);
  UpdateSession session(authenticator, nonce, verifier, sink, safety);
  const UpdateManifest manifest = validManifest();
  SessionInfo info{};
  const uint8_t bytes[] = {1, 2, 3, 4};

  HYDRO_CHECK_EQ(session.open("123456", 6, 0, manifest, currentIdentity(), 100, info),
                 SessionOpenStatus::kAccepted);
  HYDRO_CHECK_EQ(session.write(info.session_id, 1, bytes, sizeof(bytes)),
                 ImageWriteStatus::kAccepted);
  HYDRO_CHECK_EQ(session.commit(info.session_id, 2), CommitStatus::kLowLevelLatched);
  HYDRO_CHECK(!sink.activated);
}

HYDRO_TEST(UpdateSession, waits_for_safe_loads_then_activates) {
  FakePinStore pin_store;
  FakePinVerifier pin_verifier;
  FakeNonce nonce;
  FakeVerifier verifier;
  FakeSink sink;
  FakeSafety safety;
  safety.loads_safe = false;
  hydro::update::PinAuthenticator authenticator(pin_verifier, pin_store);
  UpdateSession session(authenticator, nonce, verifier, sink, safety);
  const UpdateManifest manifest = validManifest();
  SessionInfo info{};
  const uint8_t bytes[] = {1, 2, 3, 4};

  HYDRO_CHECK_EQ(session.open("123456", 6, 0, manifest, currentIdentity(), 100, info),
                 SessionOpenStatus::kAccepted);
  HYDRO_CHECK_EQ(session.write(info.session_id, 1, bytes, sizeof(bytes)),
                 ImageWriteStatus::kAccepted);
  HYDRO_CHECK_EQ(session.commit(info.session_id, 2), CommitStatus::kWaitingForSafeState);
  safety.loads_safe = true;
  HYDRO_CHECK_EQ(session.commit(info.session_id, 3), CommitStatus::kCommitted);
  HYDRO_CHECK(sink.activated);
}