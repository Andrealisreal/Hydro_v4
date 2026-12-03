#pragma once

#include <PubSubClient.h>
#include <WiFiClientSecure.h>
#include <atomic>
#include <cstdint>

#include "hydro/mqtt/mqtt_settings.hpp"
#include "hydro/web/status_json.hpp"
#include "hydro/web/status_store.hpp"

#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

namespace hydro {
namespace net {

/// @brief MQTT publisher running outside the safety/control loop.
///
/// @details TLS handshakes and PubSubClient socket waits run in a dedicated
/// FreeRTOS task on core 0. A broker outage therefore cannot stop the control
/// loop, safety latch, relay application or local schedules.
class MqttPublisher final {
public:
  /// @brief Create a publisher reading status snapshots from the store.
  /// @param store Store owned by the control loop and web task.
  explicit MqttPublisher(web::StatusStore& store) noexcept;

  /// @brief Start the MQTT task.
  /// @return false if the task could not be created.
  bool begin() noexcept;

  /// @brief Replace the active connection settings.
  /// @param settings Valid settings copied into the task mailbox.
  void applySettings(const mqtt::MqttSettings& settings) noexcept;

  /// @brief Current transport state.
  [[nodiscard]] mqtt::ConnectionState state() const noexcept;

  /// @brief Number of connection attempts after the first successful session.
  [[nodiscard]] uint32_t reconnects() const noexcept;

  /// @brief Number of failed MQTT publications.
  [[nodiscard]] uint32_t publishFailures() const noexcept;

  /// @brief millis() of the last successful publication.
  [[nodiscard]] uint32_t lastPublishMs() const noexcept;

  /// @brief Error code returned by the last MQTT connection attempt.
  /// @return `0` after a successful connection, otherwise a PubSubClient state code.
  [[nodiscard]] int32_t lastConnectError() const noexcept;

  /// @brief Error code reported by the TLS socket after the last failed attempt.
  /// @return ESP-TLS error code, or `0` after a successful connection.
  [[nodiscard]] int32_t lastTlsError() const noexcept;

private:
  struct EventRecord {
    char category[16];
    char type[32];
    char reason[32];
    uint32_t event_id;
    uint32_t uptime_ms;
    uint32_t local_seconds;
    uint16_t year;
    uint8_t month;
    uint8_t day;
    uint8_t hour;
    uint8_t minute;
    uint8_t second;
    uint32_t duration_ms;
    bool time_reliable;
    bool has_duration;
    bool has_reason;
  };

  static void taskEntry(void* argument) noexcept;
  void run() noexcept;
  void setState(mqtt::ConnectionState state) noexcept;
  void disconnectGracefully() noexcept;
  bool connect(const mqtt::MqttSettings& settings, uint32_t now_ms) noexcept;
  bool publishStatus() noexcept;
  bool publishQueuedEvent() noexcept;
  bool queueEvent(const web::StatusSnapshot& snapshot, const char* category, const char* type,
                  const char* reason = nullptr, uint32_t duration_ms = 0,
                  bool has_duration = false) noexcept;
  void observeSnapshot(const web::StatusSnapshot& snapshot) noexcept;
  void makeTopic(char* out, size_t capacity, const mqtt::MqttSettings& settings,
                 const char* suffix) const noexcept;

  web::StatusStore& _store;
  WiFiClientSecure _tls;
  PubSubClient _client;
  mqtt::MqttSettings _settings = mqtt::kDefaults;
  mqtt::MqttSettings _session_settings = mqtt::kDefaults;
  portMUX_TYPE _settings_mux = portMUX_INITIALIZER_UNLOCKED;
  std::atomic<uint32_t> _settings_generation{0};
  std::atomic<uint8_t> _state{static_cast<uint8_t>(mqtt::ConnectionState::kDisabled)};
  std::atomic<uint32_t> _reconnects{0};
  std::atomic<uint32_t> _publish_failures{0};
  std::atomic<uint32_t> _last_publish_ms{0};
  std::atomic<int32_t> _last_connect_error{MQTT_DISCONNECTED};
  std::atomic<int32_t> _last_tls_error{0};
  std::atomic<bool> _started{false};
  uint32_t _seen_generation = 0;
  uint32_t _next_attempt_ms = 0;
  uint8_t _backoff_index = 0;
  uint32_t _event_id = 0;
  uint32_t _boot_id = 0;
  bool _was_running = false;
  bool _load_states_initialized = false;
  bool _last_light_on = false;
  bool _last_heater_on = false;
  bool _last_compressor_on = false;
  uint32_t _light_started_ms = 0;
  uint32_t _heater_started_ms = 0;
  uint32_t _compressor_started_ms = 0;
  bool _had_connection = false;
  bool _blocked_reported = false;
  static constexpr uint8_t kEventQueueCapacity = 16;
  EventRecord _event_queue[kEventQueueCapacity] = {};
  uint8_t _event_queue_head = 0;
  uint8_t _event_queue_count = 0;
  char _payload[web::kStatusJsonCapacity] = {};
  char _topic[256] = {};
  char _client_id[64] = {};
};

}  // namespace net
}  // namespace hydro