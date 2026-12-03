#pragma once

#include <cstdint>

#include "hydro/log/log_manager.hpp"

namespace hydro {
namespace net {

/// @brief Обновление прошивки по воздуху через ArduinoOTA.
///
/// @details Согласно AGENTS.md §10.2: порт UDP 3232 и mDNS задаются явно,
/// без этих вызовов OTA не отвечает. Пароль берётся из secrets.h.
/// Начало, прогресс и завершение обновления фиксируются в журнале: обновление
/// меняет прошивку, и без записи причина изменившегося поведения теряется.
class OtaManager {
public:
  /// @brief Привязать журнал для фиксации событий OTA.
  /// @param journal Журнал; должен жить дольше менеджера.
  void setJournal(log::LogManager* journal) noexcept { _journal = journal; }

  /// @brief Настроить и запустить OTA-сервер.
  /// @param hostname Имя устройства в сети (mDNS).
  /// @param password Пароль OTA.
  /// @return true, если сервер запущен.
  bool begin(const char* hostname, const char* password);

  /// @brief Обработать входящие OTA-запросы. Вызывается из loop().
  void update();

  /// @brief Остановить OTA-сервер.
  ///
  /// @details Нужно, когда сеть исчезает по нашей воле (диагностический опыт):
  /// сокет UDP 3232 и mDNS-регистрация привязаны к прежнему адресу. После
  /// возврата сети цикл управления поднимет сервер заново, потому что
  /// isStarted() снова станет false.
  void end() noexcept;

  /// @brief Признак запущенного OTA-сервера.
  [[nodiscard]] bool isStarted() const noexcept { return _started; }

  /// @brief Признак идущего обновления.
  [[nodiscard]] bool isUpdating() const noexcept { return _updating; }

  /// @brief Прогресс текущего обновления в процентах.
  [[nodiscard]] uint8_t progressPercent() const noexcept { return _progress; }

private:
  /// @brief Записать событие OTA в журнал, если он привязан.
  void logEvent(log::EventCode code, int16_t value = 0) noexcept;

  log::LogManager* _journal = nullptr;
  bool _started = false;
  bool _updating = false;
  uint8_t _progress = 0;
};

}  // namespace net
}  // namespace hydro
