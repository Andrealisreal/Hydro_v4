#pragma once

#include <cstdint>

#include "hydro/time/time_manager.hpp"

namespace hydro {
namespace net {

/// @brief Параметры синхронизации времени по сети.
namespace ntp_defaults {

/// @brief Сервер времени по умолчанию.
constexpr char kServer[] = "pool.ntp.org";

/// @brief Период повторной сверки после первой успешной синхронизации, мс.
constexpr uint32_t kResyncIntervalMs = 6u * 60u * 60u * 1000u;

/// @brief Период сверки во время отказа RTC, мс.
constexpr uint32_t kRecoverySyncIntervalMs = 60u * 1000u;

/// @brief Период ожидания первого ответа SNTP, мс.
constexpr uint32_t kFirstSyncIntervalMs = 10u * 1000u;

}  // namespace ntp_defaults

/// @brief Сверка часов по SNTP (стек ESP-IDF, внешних библиотек не требует).
///
/// @details Модуль только поставляет эталонное время в TimeManager: сам он не
/// хранит время и не влияет на расписания. Пока сеть недоступна, update()
/// ничего не делает, и установка продолжает идти от RTC (план §3.7.3).
///
/// Обновление никогда не блокирует цикл: используется неблокирующий опрос
/// системного времени, а не ожидание ответа сервера.
class NtpClient {
public:
  /// @brief Создать клиент.
  /// @param time_manager Владелец времени, которому передаётся эталон.
  explicit NtpClient(time::TimeManager& time_manager) noexcept;

  /// @brief Запустить SNTP. Вызывается один раз; сеть может быть ещё не готова.
  /// @param server Имя NTP-сервера.
  void begin(const char* server = ntp_defaults::kServer);

  /// @brief Продвинуть синхронизацию. Вызывается из loop().
  /// @param now_ms Текущее значение millis().
  void update(uint32_t now_ms);

  /// @brief Попросить SNTP немедленно начать внеочередную синхронизацию.
  ///
  /// @details Вызывается не чаще раза в минуту при подозрении на отказ RTC.
  void requestSync() noexcept;

  /// @brief Хотя бы одна синхронизация прошла успешно.
  [[nodiscard]] bool everSynced() const noexcept { return _synced_once; }

  /// @brief Число успешных применений эталонного времени.
  [[nodiscard]] uint32_t syncCount() const noexcept { return _sync_count; }

private:
  /// @brief Взять текущее системное время (UTC) и проверить его.
  [[nodiscard]] static bool readUtc(time::DateTime& out) noexcept;

  time::TimeManager& _time;
  bool _started;
  bool _synced_once;
  uint32_t _sync_count;
  uint32_t _last_poll_ms;
  bool _force_poll;     ///< Сверка запрошена вне графика.
  bool _recovery_mode;  ///< Для SNTP включён минутный интервал восстановления.
  const char* _server;  ///< Имя сервера, переданное в configTime().
};

}  // namespace net
}  // namespace hydro