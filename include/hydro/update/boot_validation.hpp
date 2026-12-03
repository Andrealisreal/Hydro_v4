#pragma once

#include <cstdint>

namespace hydro {
namespace update {

/// @brief Время, в течение которого новый образ должен оставаться рабочим.
constexpr uint32_t kBootValidationWindowMs = 60U * 1000U;

/// @brief Минимально допустимый свободный heap во время проверки, байт.
///
/// Значение оставляет запас для Wi-Fi, веб-задачи, I²C и FreeRTOS, но не
/// позволяет подтвердить образ с опасно малым запасом памяти.
constexpr uint32_t kBootValidationMinFreeHeapBytes = 48U * 1024U;

/// @brief Состояние проверки только что загруженного OTA-образа.
enum class BootValidationState : uint8_t {
  kInactive = 0,
  kWaiting,
  kValidated,
  kRollbackRequested,
  kFailed,
};

/// @brief Причина, по которой образ не был подтверждён.
enum class BootValidationFailure : uint8_t {
  kNone = 0,
  kSafetyNotInitialized,
  kCriticalI2c,
  kRelaysUnsafe,
  kCriticalMemory,
  kWebUnavailable,
  kMarkValidFailed,
  kRollbackFailed,
};

/// @brief Событие, произошедшее после очередного шага проверки.
enum class BootValidationAction : uint8_t {
  kNone = 0,
  kStarted,
  kValidated,
  kRollbackRequested,
  kFailed,
};

/// @brief Локальные признаки готовности контроллера к подтверждению образа.
struct BootValidationInput {
  bool safety_initialized;
  bool critical_i2c_failure;
  bool relays_safe;
  uint32_t heap_free;
  uint32_t heap_min_free;
  bool network_available;
  bool web_task_started;
};

/// @brief Платформенные операции загрузчика ESP32.
class BootValidationPort {
public:
  virtual ~BootValidationPort() {}

  /// @brief Узнать, ожидает ли текущий образ подтверждения загрузки.
  [[nodiscard]] virtual bool pendingVerify() const noexcept = 0;

  /// @brief Подтвердить текущий образ и отменить автоматический rollback.
  [[nodiscard]] virtual bool markValid() noexcept = 0;

  /// @brief Пометить образ неисправным и запросить возврат к предыдущему слоту.
  /// @return false, если загрузчик не смог принять запрос.
  [[nodiscard]] virtual bool rollbackAndReboot() noexcept = 0;
};

/// @brief Чистая политика boot validation, независимая от ESP32 и сети.
class BootValidation {
public:
  /// @brief Создать проверку поверх адаптера загрузчика.
  explicit BootValidation(BootValidationPort& port) noexcept;

  /// @brief Начать проверку, если загрузчик пометил образ как pending.
  /// @return true, если текущий образ действительно требует проверки.
  [[nodiscard]] bool begin() noexcept;

  /// @brief Выполнить один шаг проверки из основного управляющего цикла.
  /// @param now_ms Текущее значение `millis()`.
  /// @param input Локальные признаки состояния подсистем.
  /// @return Одноразовое событие, произошедшее на этом шаге.
  [[nodiscard]] BootValidationAction update(uint32_t now_ms,
                                            const BootValidationInput& input) noexcept;

  /// @brief Текущее состояние проверки.
  [[nodiscard]] BootValidationState state() const noexcept { return _state; }

  /// @brief Причина отказа; `kNone`, если отказа не было.
  [[nodiscard]] BootValidationFailure failure() const noexcept { return _failure; }

  /// @brief Момент первого полного прохода управляющего цикла.
  [[nodiscard]] uint32_t windowStartedAtMs() const noexcept { return _window_started_ms; }

private:
  [[nodiscard]] BootValidationAction rollback(BootValidationFailure failure) noexcept;

  BootValidationPort& _port;
  BootValidationState _state;
  BootValidationFailure _failure;
  uint32_t _window_started_ms;
  bool _window_started;
};

}  // namespace update
}  // namespace hydro