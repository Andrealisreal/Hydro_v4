#pragma once

#include <cstdint>

#if defined(ARDUINO)
#include <DNSServer.h>
#else
class DNSServer {};
#endif

#include "hydro/net/wifi_settings.hpp"

namespace hydro {
namespace net {

/// @brief Состояние автомата подключения к Wi-Fi (AGENTS.md §10.1).
enum class WifiState : uint8_t {
  kIdle,        ///< Подключение не запущено.
  kConnecting,  ///< Идёт попытка подключения.
  kConnected,   ///< Соединение установлено.
  kBackoff,     ///< Ожидание перед следующей попыткой.
};

/// @brief Публичная часть сетевого состояния без паролей.
struct WifiPublicState {
  bool provisioning;
  bool ap_password_is_default;
  uint8_t profile_count;
  char ap_ssid[kWifiSsidLength];
  char profile_ssids[kWifiMaxProfiles][kWifiSsidLength];
};

/// @brief Текстовое имя состояния для журнала и диагностики.
/// @param state Состояние автомата.
/// @return Строковое имя состояния.
[[nodiscard]] const char* toString(WifiState state) noexcept;

/// @brief Неблокирующий автомат подключения к Wi-Fi в режиме станции.
///
/// @details Переходы: IDLE → CONNECTING → CONNECTED, при неудаче
/// CONNECTING → BACKOFF → CONNECTING. Задержки берутся из retryDelayMs()
/// (5 / 10 / 20 / 30 с). Метод update() никогда не блокирует поток:
/// ни одного while (!WiFi.isConnected()).
///
/// Поддерживается несколько профилей: при неудаче попытки выбирается
/// следующий по кругу. Так установка переживает выезд платы в другую сеть
/// без перепрошивки.
class WifiManager {
public:
  /// @brief Запустить Wi-Fi по сохранённой конфигурации.
  /// @param settings Профили станции и пароль provisioning AP.
  /// @param hostname Имя устройства в сети (без суффикса .local).
  void begin(const WifiSettings& settings, const char* hostname);

  /// @brief Продвинуть автомат. Вызывается из loop() на каждом проходе.
  /// @param now_ms Текущее значение millis().
  void update(uint32_t now_ms);

  /// @brief Текущее состояние автомата.
  [[nodiscard]] WifiState state() const noexcept { return _state; }

  /// @brief Признак установленного соединения.
  [[nodiscard]] bool isConnected() const noexcept;

  /// @brief Выключить радио, не трогая состояние платы иначе.
  ///
  /// @details Нужно для диагностического опыта «влияет ли Wi-Fi на 1-Wire»:
  /// радио гасится полностью (`WIFI_OFF`), задача Wi-Fi перестаёт занимать
  /// процессор. После `resume()` соединение поднимается заново обычным
  /// автоматом, вместе с ним перезапускаются OTA и Telnet.
  void suspend() noexcept;

  /// @brief Вернуть радио и начать подключение заново.
  /// @param now_ms Текущее значение millis().
  void resume(uint32_t now_ms);

  /// @brief Применить новую конфигурацию из веб-формы.
  void applySettings(const WifiSettings& settings, uint32_t now_ms);

  /// @brief Запустить открытую для HTTP настройку через WPA2 SoftAP.
  void startProvisioning(uint32_t now_ms);

  /// @brief Радио выключено принудительно.
  [[nodiscard]] bool isSuspended() const noexcept { return _suspended; }

  /// @brief Есть ли доступный HTTP-интерфейс: STA или provisioning AP.
  [[nodiscard]] bool webAvailable() const noexcept { return isConnected() || _provisioning; }

  /// @brief Контроллер сейчас раздаёт сеть настройки.
  [[nodiscard]] bool isProvisioning() const noexcept { return _provisioning; }

  /// @brief Скопировать сетевые поля для веб-снимка без паролей.
  void copyPublicState(WifiPublicState& out) const noexcept;

  /// @brief Номер текущей попытки подключения.
  [[nodiscard]] uint32_t attempt() const noexcept { return _attempt; }

  /// @brief Текущий профиль сети.
  /// @return SSID активного профиля либо пустая строка до begin().
  [[nodiscard]] const char* currentSsid() const noexcept;

  /// @brief Уровень сигнала в дБм; 0, если соединения нет.
  [[nodiscard]] int32_t rssi() const noexcept;

  /// @brief IP-адрес устройства в виде строки; "0.0.0.0", если соединения нет.
  [[nodiscard]] const char* ipAddress() const noexcept;

  /// @brief Сколько миллисекунд осталось до следующей попытки в состоянии BACKOFF.
  /// @param now_ms Текущее значение millis().
  /// @return Остаток ожидания в миллисекундах; 0 вне состояния BACKOFF.
  [[nodiscard]] uint32_t backoffRemainingMs(uint32_t now_ms) const noexcept;

private:
  /// @brief Предельное время одной попытки подключения.
  static constexpr uint32_t kConnectTimeoutMs = 15000;

  void startAttempt(uint32_t now_ms);
  void enterBackoff(uint32_t now_ms);
  void onConnected();
  void startAccessPoint();
  void stopAccessPoint();
  void configureStation();
  void configureStationWithAccessPoint();

  WifiState _state = WifiState::kIdle;
  uint32_t _attempt = 0;
  uint32_t _backoff_deadline_ms = 0;
  uint32_t _attempt_started_ms = 0;
  WifiProfile _profiles[kWifiMaxProfiles] = {};
  uint8_t _profile_count = 0;
  uint8_t _profile_index = 0;
  const char* _hostname = nullptr;
  bool _suspended = false;
  bool _provisioning = false;
  bool _ever_connected = false;
  uint32_t _failed_attempts = 0;
  char _ap_password[kWifiPasswordLength] = {};
  char _ap_ssid[kWifiSsidLength] = {};
  DNSServer _dns;
};

}  // namespace net
}  // namespace hydro