#pragma once

#include <cstdint>

#include "hydro/relays/loads.hpp"
#include "hydro/safety/safety_logic.hpp"

namespace hydro {
namespace service {

/// @brief Канал сервисного режима (план §P11.1).
///
/// @details Порядок совпадает с порядком кнопок на странице: вентиляторы, насос,
/// свет, нагреватель, компрессор.
enum class ServiceChannel : uint8_t {
  kFans = 0,    ///< Вентиляторы (модуль 0x10, K1).
  kPump,        ///< Насос (модуль 0x10, K2, ШИМ).
  kLight,       ///< Освещение (модуль 0x08, оба канала).
  kHeater,      ///< Нагреватель (модуль 0x09, K1).
  kCompressor,  ///< Компрессор (модуль 0x09, K2, нормально-замкнутый контакт).
  kCount,
};

/// @brief Число каналов сервисного режима.
constexpr uint8_t kServiceChannelCount = static_cast<uint8_t>(ServiceChannel::kCount);

/// @brief Длительность сеанса сервисного режима, мс.
///
/// @details Сеанс ограничен по времени: оператор включает канал руками и может
/// отвлечься, а насос без ограничения залил бы установку. Любая новая команда
/// продлевает сеанс. Значение вынесено в константу, чтобы менять одной правкой.
constexpr uint32_t kServiceTimeoutMs = 600000;  // 10 минут

/// @brief Причина отказа в команде.
enum class DenyReason : uint8_t {
  kNone = 0,              ///< Команда разрешена.
  kLowLevelLatched,       ///< Защёлкнута авария низкого уровня.
  kCriticalI2c,           ///< Потерян модуль нагрузок 0x09 или 0x10.
  kTemperatureInvalid,    ///< Температура жидкости недостоверна: нагрев запрещён.
  kPumpDisabled,          ///< Уровень ШИМ насоса равен нулю: полив отключён настройками.
  kTimeUnreliable,        ///< Автополив запрещён из-за недостоверного времени.
  kWateringWindowClosed,  ///< Текущее время вне окна автополива.
  kAutomationHold,        ///< Автоматика удерживает нагрузки после старта/сбоя.
  kStageRunDisabled,      ///< Для текущей стадии не задан рабочий интервал.
  kPumpAlreadyRunning,    ///< Насос уже выполняет рабочую фазу.
  kServiceActive,         ///< Активен сервисный сеанс, который владеет нагрузками.
  kNoManualWatering,      ///< Разового ручного полива сейчас нет.
};

/// @brief Решение по одному каналу.
struct Permission {
  bool allowed;       ///< Команда разрешена.
  DenyReason reason;  ///< Причина отказа; kNone при разрешении.
};

/// @brief Единая проверка разрешения канала (план §P11.3).
///
/// @details Единственная функция, которая решает, можно ли включить канал в
/// сервисном режиме. Её вызывают и страница (чтобы показать причину), и
/// исполнитель команды (чтобы отказать). Дублей проверки нет: иначе страница и
/// логика могли бы разойтись, и кнопка выглядела бы рабочей, ничего не включая.
///
/// @param channel Канал.
/// @param verdict Текущее решение правил защиты.
/// @param temperature_valid Температура жидкости достоверна.
/// @param pump_pwm_level Настроенный уровень ШИМ насоса.
[[nodiscard]] Permission checkChannel(ServiceChannel channel, const safety::SafetyVerdict& verdict,
                                      bool temperature_valid, uint16_t pump_pwm_level) noexcept;

/// @brief Проверить разрешение на разовый полив из сервисной страницы.
/// @param verdict Текущее решение защиты.
/// @param window_open Окно автополива открыто по достоверному времени.
/// @param hold Активно стартовое/аварийное удержание нагрузок.
/// @param service_active Активен сервисный сеанс, владеющий выходами.
/// @param pump_running Насос уже выполняет рабочую фазу.
/// @param pump_pwm_level Действующий уровень ШИМ.
/// @param run_seconds Длительность работы насоса текущей стадии.
/// @return Разрешение и причина отказа; используется и кнопкой, и обработчиком.
[[nodiscard]] Permission checkManualWatering(const safety::SafetyVerdict& verdict, bool window_open,
                                             bool hold, bool service_active, bool pump_running,
                                             uint16_t pump_pwm_level,
                                             uint16_t run_seconds) noexcept;

/// @brief Имя канала для журнала и JSON.
[[nodiscard]] const char* channelName(ServiceChannel channel) noexcept;

/// @brief Причина отказа по-русски для страницы.
[[nodiscard]] const char* denyReasonText(DenyReason reason) noexcept;

/// @brief Стабильный англоязычный токен причины отказа для JSON.
[[nodiscard]] const char* denyReasonToken(DenyReason reason) noexcept;

/// @brief Сеанс сервисного режима: какие каналы оператор включил вручную.
///
/// @details Чистая логика: не пишет в реле и не читает пины. Требуемый набор
/// нагрузок отдаётся через demand(), а ограничения накладывает
/// `safety::clampDemand()` — та же точка, что и для автоматики. Поэтому обойти
/// защиту сервисным режимом невозможно.
class ServiceMode {
public:
  ServiceMode() noexcept;

  /// @brief Начать или продлить сеанс.
  /// @param now_ms Текущее значение millis().
  void begin(uint32_t now_ms) noexcept;

  /// @brief Завершить сеанс и снять все каналы.
  void exit() noexcept;

  /// @brief Включить или выключить канал.
  void setChannel(ServiceChannel channel, bool on) noexcept;

  /// @brief Снять все каналы, оставив сеанс активным.
  void allOff() noexcept;

  /// @brief Продвинуть сеанс: истечение времени завершает его.
  /// @param now_ms Текущее значение millis().
  void update(uint32_t now_ms) noexcept;

  /// @brief Сеанс активен.
  [[nodiscard]] bool active() const noexcept { return _active; }

  /// @brief Канал включён оператором.
  [[nodiscard]] bool isOn(ServiceChannel channel) const noexcept;

  /// @brief Остаток сеанса, мс; 0 вне сеанса.
  [[nodiscard]] uint32_t remainingMs(uint32_t now_ms) const noexcept;

  /// @brief Сеанс завершился по времени на последнем update().
  [[nodiscard]] bool justExpired() const noexcept { return _just_expired; }

  /// @brief Требуемый набор нагрузок по командам оператора.
  /// @param pump_pwm_level Уровень ШИМ насоса из настроек.
  [[nodiscard]] relays::LoadDemand demand(uint16_t pump_pwm_level) const noexcept;

private:
  bool _active;
  bool _just_expired;
  uint32_t _deadline_ms;
  bool _on[kServiceChannelCount];
};

}  // namespace service
}  // namespace hydro