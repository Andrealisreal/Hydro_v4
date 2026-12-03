#include "hydro/net/ntp_client.hpp"

#include <Arduino.h>
#include <esp_sntp.h>
#include <time.h>

#include "hydro/time/date_time.hpp"

namespace hydro {
namespace net {
namespace {

/// @brief 2024-01-01T00:00:00Z: всё, что меньше, считается «время не пришло».
constexpr time_t kMinSynchronizedUnixTime = 1704067200;

/// @brief Проверка истечения интервала с учётом переполнения millis().
bool elapsed(uint32_t now_ms, uint32_t since_ms, uint32_t interval_ms) {
  return static_cast<uint32_t>(now_ms - since_ms) >= interval_ms;
}

}  // namespace

NtpClient::NtpClient(time::TimeManager& time_manager) noexcept
    : _time(time_manager),
      _started(false),
      _synced_once(false),
      _sync_count(0),
      _last_poll_ms(0),
      _force_poll(false),
      _recovery_mode(false),
      _server(nullptr) {}

void NtpClient::begin(const char* server) {
  if (_started) {
    return;
  }
  // Нулевое смещение: SNTP отдаёт UTC, местное время считает TimeManager.
  configTime(0, 0, server);
  esp_sntp_set_sync_interval(ntp_defaults::kResyncIntervalMs);
  _server = server;
  _started = true;
  _last_poll_ms = millis();
}

void NtpClient::requestSync() noexcept {
  _force_poll = true;
  if (_recovery_mode) {
    return;
  }

  _recovery_mode = true;
  // Один системный NTP-клиент продолжает работать, но чаще обновляет часы.
  // Не пересоздаём configTime на каждом запросе: это могло бы перезапускать
  // SNTP-задачу и делать синхронизацию менее предсказуемой.
  esp_sntp_set_sync_interval(ntp_defaults::kRecoverySyncIntervalMs);
  esp_sntp_restart();
}

void NtpClient::update(uint32_t now_ms) {
  if (!_started) {
    return;
  }

  if (!_time.isSuspect() && _recovery_mode) {
    _recovery_mode = false;
    esp_sntp_set_sync_interval(ntp_defaults::kResyncIntervalMs);
  }

  // До первой синхронизации опрашиваем часто, после — редко. При отказе RTC
  // requestSync() включает минутный режим и повторно запускает SNTP.
  const uint32_t interval = _recovery_mode ? ntp_defaults::kRecoverySyncIntervalMs
                                           : (_synced_once ? ntp_defaults::kResyncIntervalMs
                                                           : ntp_defaults::kFirstSyncIntervalMs);
  const bool forced = _force_poll;
  if (!forced && !elapsed(now_ms, _last_poll_ms, interval)) {
    return;
  }
  _force_poll = false;
  _last_poll_ms = now_ms;

  time::DateTime utc = {};
  if (!readUtc(utc)) {
    return;  // сеть недоступна или SNTP ещё не ответил
  }

  const time::TimeStatus status = _time.applyNetworkReference(utc, now_ms);
  if (status == time::TimeStatus::kOk || status == time::TimeStatus::kRtcWriteFailed) {
    _synced_once = true;
    ++_sync_count;
  }
}

bool NtpClient::readUtc(time::DateTime& out) noexcept {
  // Полная квалификация: имя time перекрыто пространством hydro::time.
  const time_t now = ::time(nullptr);
  if (now < kMinSynchronizedUnixTime) {
    return false;
  }

  struct tm utc_tm = {};
  if (gmtime_r(&now, &utc_tm) == nullptr) {
    return false;
  }

  time::DateTime value = {};
  value.year = static_cast<uint16_t>(utc_tm.tm_year + 1900);
  value.month = static_cast<uint8_t>(utc_tm.tm_mon + 1);
  value.day = static_cast<uint8_t>(utc_tm.tm_mday);
  value.hour = static_cast<uint8_t>(utc_tm.tm_hour);
  value.minute = static_cast<uint8_t>(utc_tm.tm_min);
  value.second = static_cast<uint8_t>(utc_tm.tm_sec);

  if (!time::isValid(value)) {
    return false;
  }
  out = value;
  return true;
}

}  // namespace net
}  // namespace hydro