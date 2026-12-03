#pragma once

#include <cstddef>
#include <cstdint>

namespace hydro {
namespace update {

/// @brief Длина PIN заводского контроллера.
constexpr uint8_t kPinLength = 6;

/// @brief Ограничение ошибок PIN до короткой блокировки.
constexpr uint8_t kShortLockFailureCount = 3;

/// @brief Короткая блокировка после трёх ошибок, мс.
constexpr uint32_t kShortLockMs = 60U * 1000U;

/// @brief Ограничение последовательных ошибок до длинной блокировки.
constexpr uint8_t kLongLockFailureCount = 10;

/// @brief Длинная блокировка после десяти ошибок, мс.
constexpr uint32_t kLongLockMs = 30U * 60U * 1000U;

/// @brief Срок жизни локальной update-сессии, мс.
constexpr uint32_t kSessionTtlMs = 10U * 60U * 1000U;

/// @brief Размер hex-строки идентификатора/nonce с завершающим нулём.
constexpr uint8_t kSessionTokenLength = 33;

/// @brief Размер строковых полей манифеста.
constexpr uint8_t kUpdateModelLength = 32;
constexpr uint8_t kUpdateHardwareRevisionLength = 16;
constexpr uint8_t kUpdateProductLength = 24;
constexpr uint8_t kUpdateVersionLength = 16;
constexpr uint8_t kUpdateTagLength = 48;
constexpr uint8_t kUpdateHashLength = 65;

/// @brief Признак подтверждённой поддержки boot validation и rollback.
///
/// Два OTA-слота и запись образа в неактивный слот не доказывают, что загрузчик
/// автоматически вернёт предыдущий образ после неудачного старта. Значение
/// станет `true` только после реализации и проверки boot validation.
constexpr bool kRollbackSupported = false;

/// @brief Максимальная длина canonical JSON manifest с завершающим нулём.
constexpr uint16_t kCanonicalManifestLength = 1024;

/// @brief Максимальная длина Base64 detached ECDSA signature.
constexpr uint8_t kManifestSignatureLength = 129;

/// @brief Состояние счётчика попыток, сохраняемое в NVS-адаптере.
struct PinSecurityState {
  uint8_t failed_attempts;
  bool locked;
  uint32_t lock_started_ms;
  uint32_t lock_duration_ms;
};

/// @brief Хранилище состояния защиты PIN.
class PinSecurityStore {
public:
  virtual ~PinSecurityStore() {}

  /// @brief Загрузить состояние; отсутствие записи должно вернуть defaults.
  [[nodiscard]] virtual bool load(PinSecurityState& out) noexcept = 0;

  /// @brief Атомарно сохранить состояние.
  [[nodiscard]] virtual bool save(const PinSecurityState& state) noexcept = 0;
};

/// @brief Проверка PIN через адаптер salted hash.
class PinCredentialVerifier {
public:
  virtual ~PinCredentialVerifier() {}

  /// @brief Сравнить PIN с хешем, сохранённым на контроллере.
  [[nodiscard]] virtual bool verify(const char* pin, size_t length) noexcept = 0;
};

enum class PinAuthStatus : uint8_t {
  kAccepted = 0,
  kInvalidFormat,
  kLocked,
  kWrongPin,
  kStorageError,
};

/// @brief Защита локальной сессии от перебора PIN.
class PinAuthenticator {
public:
  PinAuthenticator(PinCredentialVerifier& verifier, PinSecurityStore& store) noexcept;

  /// @brief Проверить PIN и обновить persistent-счётчик.
  /// @param pin Строка из ровно шести цифр.
  /// @param length Длина строки без завершающего нуля.
  /// @param now_ms Текущее `millis()`.
  [[nodiscard]] PinAuthStatus authenticate(const char* pin, size_t length,
                                           uint32_t now_ms) noexcept;

  /// @brief Получить состояние защиты для диагностики без открытого PIN.
  [[nodiscard]] const PinSecurityState& state() const noexcept { return _state; }

private:
  [[nodiscard]] bool ensureLoaded() noexcept;
  [[nodiscard]] bool isLocked(uint32_t now_ms) const noexcept;
  void clearLock() noexcept;

  PinCredentialVerifier& _verifier;
  PinSecurityStore& _store;
  PinSecurityState _state;
  bool _loaded;
};

/// @brief Идентичность уже работающего контроллера.
struct ControllerIdentity {
  char model[kUpdateModelLength];
  char hardware_revision[kUpdateHardwareRevisionLength];
  char firmware_version[kUpdateVersionLength];
  uint16_t update_protocol_version;
};

/// @brief Подписанные метаданные образа контроллера.
struct UpdateManifest {
  uint8_t manifest_version;
  char product[kUpdateProductLength];
  char model[kUpdateModelLength];
  char hardware_revision[kUpdateHardwareRevisionLength];
  char firmware_version[kUpdateVersionLength];
  char web_version[kUpdateVersionLength];
  char release_tag[kUpdateTagLength];
  char min_allowed_firmware_version[kUpdateVersionLength];
  char sha256[kUpdateHashLength];
  char canonical_json[kCanonicalManifestLength];
  char signature_base64[kManifestSignatureLength];
  uint32_t image_size;
  uint16_t update_protocol_version;
};

/// @brief Источник криптографической случайности для session/nonce.
class NonceSource {
public:
  virtual ~NonceSource() {}
  [[nodiscard]] virtual bool fill(uint8_t* out, size_t length) noexcept = 0;
};

/// @brief Проверка detached подписи manifest и результата hash образа.
class PackageVerifier {
public:
  virtual ~PackageVerifier() {}

  /// @brief Проверить, что production public key загружен.
  [[nodiscard]] virtual bool keyConfigured() const noexcept = 0;

  /// @brief Проверить ECDSA P-256/SHA-256 подпись canonical manifest.
  [[nodiscard]] virtual bool verifyManifest(const UpdateManifest& manifest) noexcept = 0;

  /// @brief Сравнить итоговый SHA-256 потоково записанного образа.
  [[nodiscard]] virtual bool verifyImageHash(const char* expected_sha256,
                                             const char* actual_sha256) noexcept = 0;
};

/// @brief Потоковый writer неактивного OTA-слота.
class ImageSink {
public:
  virtual ~ImageSink() {}

  [[nodiscard]] virtual uint32_t maxImageSize() const noexcept = 0;
  [[nodiscard]] virtual bool begin(uint32_t image_size) noexcept = 0;
  [[nodiscard]] virtual bool write(const uint8_t* data, size_t length) noexcept = 0;
  [[nodiscard]] virtual bool finish(char* out_sha256, size_t out_capacity) noexcept = 0;
  [[nodiscard]] virtual bool activate() noexcept = 0;
  virtual void abort() noexcept = 0;
};

/// @brief Состояние, которое update может только наблюдать, но не менять.
class UpdateSafety {
public:
  virtual ~UpdateSafety() {}

  /// @brief Защёлка низкого уровня активна; commit должен быть запрещён.
  [[nodiscard]] virtual bool lowLevelLatched() const noexcept = 0;

  /// @brief Все нагрузки дошли до безопасного состояния.
  [[nodiscard]] virtual bool loadsAreSafe() const noexcept = 0;

  /// @brief Сервисный сеанс активен; commit должен быть запрещён.
  [[nodiscard]] virtual bool serviceModeActive() const noexcept = 0;
};

enum class CompatibilityStatus : uint8_t {
  kCompatible = 0,
  kInvalidVersion,
  kModelMismatch,
  kHardwareMismatch,
  kProtocolMismatch,
  kDowngradeBlocked,
  kBelowMinimumVersion,
};

/// @brief Проверить manifest относительно текущего контроллера.
[[nodiscard]] CompatibilityStatus checkCompatibility(const UpdateManifest& manifest,
                                                     const ControllerIdentity& current) noexcept;

enum class SessionState : uint8_t {
  kIdle = 0,
  kReceiving,
  kReady,
  kWaitingForSafeState,
  kCommitted,
  kFailed,
};

struct SessionInfo {
  char session_id[kSessionTokenLength];
  char nonce[kSessionTokenLength];
  uint32_t expires_at_ms;
  uint32_t expected_size;
};

struct UpdateStatus {
  SessionState state;
  uint32_t received_bytes;
  uint32_t expected_bytes;
  uint32_t expires_at_ms;
};

enum class SessionOpenStatus : uint8_t {
  kAccepted = 0,
  kBusy,
  kPinRejected,
  kPinLocked,
  kPinStorageError,
  kManifestInvalid,
  kKeyNotConfigured,
  kSignatureInvalid,
  kCompatibilityRejected,
  kImageTooLarge,
  kStorageError,
};

enum class ImageWriteStatus : uint8_t {
  kAccepted = 0,
  kNoSession,
  kExpired,
  kWrongSession,
  kTooLarge,
  kStorageError,
  kHashMismatch,
  kTransportAborted,
};

enum class CommitStatus : uint8_t {
  kCommitted = 0,
  kNoSession,
  kExpired,
  kWrongSession,
  kNotReady,
  kLowLevelLatched,
  kServiceActive,
  kWaitingForSafeState,
  kActivationFailed,
};

/// @brief Чистая state machine локального обновления контроллера.
class UpdateSession {
public:
  UpdateSession(PinAuthenticator& pin, NonceSource& nonce, PackageVerifier& verifier,
                ImageSink& sink, UpdateSafety& safety) noexcept;

  /// @brief Открыть единственную сессию после PIN/manifest/compatibility checks.
  [[nodiscard]] SessionOpenStatus open(const char* pin, size_t pin_length, uint32_t now_ms,
                                       const UpdateManifest& manifest,
                                       const ControllerIdentity& current, uint32_t max_image_size,
                                       SessionInfo& out) noexcept;

  /// @brief Принять очередной HTTP body chunk без хранения образа в RAM.
  [[nodiscard]] ImageWriteStatus write(const char* session_id, uint32_t now_ms, const uint8_t* data,
                                       size_t length) noexcept;

  /// @brief Проверить состояние сессии.
  [[nodiscard]] bool status(const char* session_id, uint32_t now_ms, UpdateStatus& out) noexcept;

  /// @brief Активировать уже проверенный неактивный OTA-слот.
  [[nodiscard]] CommitStatus commit(const char* session_id, uint32_t now_ms) noexcept;

  /// @brief Отменить текущую сессию и удалить неполный образ.
  [[nodiscard]] bool cancel(const char* session_id) noexcept;

  [[nodiscard]] SessionState state() const noexcept { return _state; }

private:
  [[nodiscard]] bool hasSession() const noexcept;
  [[nodiscard]] bool matches(const char* session_id) const noexcept;
  [[nodiscard]] bool expired(uint32_t now_ms) const noexcept;
  void expire() noexcept;
  void reset() noexcept;

  PinAuthenticator& _pin;
  NonceSource& _nonce;
  PackageVerifier& _verifier;
  ImageSink& _sink;
  UpdateSafety& _safety;
  SessionState _state;
  UpdateManifest _manifest;
  SessionInfo _info;
  uint32_t _received_bytes;
  bool _session_active;
};

}  // namespace update
}  // namespace hydro