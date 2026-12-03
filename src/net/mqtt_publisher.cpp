#include "hydro/net/mqtt_publisher.hpp"

#include <Arduino.h>
#include <WiFi.h>
#include <cstdio>
#include <cstring>
#include <esp_system.h>

#include "hydro/time/date_time.hpp"
#include "hydro/web/status_json.hpp"
#include "mqtt_root_ca.hpp"

namespace hydro {
namespace net {
namespace {

constexpr uint32_t kTaskPeriodMs = 50;
constexpr uint32_t kStatusPeriodMs = 1000;
constexpr uint32_t kEventObservePeriodMs = 50;
constexpr uint32_t kBackoffMs[] = {5000, 10000, 20000, 30000};
// Буфер должен покрывать полный HTTP/MQTT status JSON. PubSubClient требует
// место также для MQTT-заголовка и имени topic, поэтому добавляем запас 256 Б.
constexpr uint16_t kPacketBufferSize = static_cast<uint16_t>(web::kStatusJsonCapacity + 256U);
constexpr uint16_t kKeepAliveSeconds = 30;
// The broker is remote and the MQTT task is isolated from the control loop.
// Two seconds is too short for a cold TLS handshake followed by CONNACK.
constexpr uint16_t kSocketTimeoutSeconds = 10;
constexpr uint32_t kMqttTaskStackBytes = 8192;
constexpr UBaseType_t kMqttTaskPriority = 1;
constexpr BaseType_t kMqttTaskCore = 0;

bool reached(uint32_t now_ms, uint32_t deadline_ms) noexcept {
  return static_cast<int32_t>(now_ms - deadline_ms) >= 0;
}

}  // namespace

MqttPublisher::MqttPublisher(web::StatusStore& store) noexcept
    : _store(store), _tls(), _client(_tls) {}

bool MqttPublisher::begin() noexcept {
  if (_started.load(std::memory_order_relaxed)) {
    return true;
  }
  _tls.setCACert(kMqttRootCa);
  _boot_id = esp_random();
  _client.setBufferSize(kPacketBufferSize);
  _client.setKeepAlive(kKeepAliveSeconds);
  _client.setSocketTimeout(kSocketTimeoutSeconds);
  const BaseType_t created =
      xTaskCreatePinnedToCore(&MqttPublisher::taskEntry, "hydro-mqtt", kMqttTaskStackBytes, this,
                              kMqttTaskPriority, nullptr, kMqttTaskCore);
  if (created == pdPASS) {
    _started.store(true, std::memory_order_relaxed);
    return true;
  }
  return false;
}

void MqttPublisher::applySettings(const mqtt::MqttSettings& settings) noexcept {
  portENTER_CRITICAL(&_settings_mux);
  _settings = settings;
  portEXIT_CRITICAL(&_settings_mux);
  _settings_generation.fetch_add(1, std::memory_order_release);
}

mqtt::ConnectionState MqttPublisher::state() const noexcept {
  return static_cast<mqtt::ConnectionState>(_state.load(std::memory_order_relaxed));
}

uint32_t MqttPublisher::reconnects() const noexcept {
  return _reconnects.load(std::memory_order_relaxed);
}

uint32_t MqttPublisher::publishFailures() const noexcept {
  return _publish_failures.load(std::memory_order_relaxed);
}

uint32_t MqttPublisher::lastPublishMs() const noexcept {
  return _last_publish_ms.load(std::memory_order_relaxed);
}

int32_t MqttPublisher::lastConnectError() const noexcept {
  return _last_connect_error.load(std::memory_order_relaxed);
}

int32_t MqttPublisher::lastTlsError() const noexcept {
  return _last_tls_error.load(std::memory_order_relaxed);
}

void MqttPublisher::taskEntry(void* argument) noexcept {
  static_cast<MqttPublisher*>(argument)->run();
}

void MqttPublisher::setState(mqtt::ConnectionState state_value) noexcept {
  _state.store(static_cast<uint8_t>(state_value), std::memory_order_relaxed);
}

void MqttPublisher::disconnectGracefully() noexcept {
  if (!_client.connected()) {
    return;
  }
  makeTopic(_topic, sizeof(_topic), _session_settings, "availability");
  _client.publish(_topic, "offline", true);
  _client.disconnect();
}

void MqttPublisher::run() noexcept {
  uint32_t last_status_ms = 0;
  uint32_t last_observe_ms = 0;
  for (;;) {
    mqtt::MqttSettings settings{};
    portENTER_CRITICAL(&_settings_mux);
    settings = _settings;
    portEXIT_CRITICAL(&_settings_mux);
    const uint32_t generation = _settings_generation.load(std::memory_order_acquire);
    const uint32_t now_ms = millis();

    if (last_observe_ms == 0 ||
        static_cast<uint32_t>(now_ms - last_observe_ms) >= kEventObservePeriodMs) {
      last_observe_ms = now_ms;
      observeSnapshot(_store.copy());
    }

    if (generation != _seen_generation) {
      _seen_generation = generation;
      disconnectGracefully();
      _next_attempt_ms = now_ms;
      _backoff_index = 0;
      _was_running = false;
      _blocked_reported = false;
    }

    if (!settings.enabled) {
      disconnectGracefully();
      setState(mqtt::ConnectionState::kDisabled);
      vTaskDelay(pdMS_TO_TICKS(kTaskPeriodMs));
      continue;
    }
    if (!WiFi.isConnected()) {
      disconnectGracefully();
      setState(mqtt::ConnectionState::kWaitingForWifi);
      vTaskDelay(pdMS_TO_TICKS(kTaskPeriodMs));
      continue;
    }

    if (_client.connected()) {
      setState(mqtt::ConnectionState::kConnected);
      if (!_client.loop()) {
        _client.disconnect();
        _next_attempt_ms = now_ms + kBackoffMs[_backoff_index];
        setState(mqtt::ConnectionState::kBackoff);
      } else if (last_status_ms == 0 ||
                 static_cast<uint32_t>(now_ms - last_status_ms) >= kStatusPeriodMs) {
        last_status_ms = now_ms;
        publishStatus();
      }
      publishQueuedEvent();
      vTaskDelay(pdMS_TO_TICKS(kTaskPeriodMs));
      continue;
    }

    if (!reached(now_ms, _next_attempt_ms)) {
      setState(mqtt::ConnectionState::kBackoff);
      vTaskDelay(pdMS_TO_TICKS(kTaskPeriodMs));
      continue;
    }

    setState(mqtt::ConnectionState::kConnecting);
    if (connect(settings, now_ms)) {
      _backoff_index = 0;
      last_status_ms = now_ms;
      publishStatus();
    } else {
      _next_attempt_ms = now_ms + kBackoffMs[_backoff_index];
      if (_backoff_index + 1 < sizeof(kBackoffMs) / sizeof(kBackoffMs[0])) {
        ++_backoff_index;
      }
      setState(mqtt::ConnectionState::kBackoff);
    }
    vTaskDelay(pdMS_TO_TICKS(kTaskPeriodMs));
  }
}

bool MqttPublisher::connect(const mqtt::MqttSettings& settings, uint32_t now_ms) noexcept {
  _client.setServer(settings.host, settings.port);
  std::snprintf(_client_id, sizeof(_client_id), "hydro-%s", settings.device_id);
  makeTopic(_topic, sizeof(_topic), settings, "availability");
  const bool connected =
      settings.username[0] == '\0'
          ? _client.connect(_client_id, nullptr, nullptr, _topic, 0, true, "offline", false)
          : _client.connect(_client_id, settings.username, settings.password, _topic, 0, true,
                            "offline", false);
  if (!connected) {
    char tls_error_text[128] = {};
    const int tls_error = _tls.lastError(tls_error_text, sizeof(tls_error_text));
    _last_connect_error.store(static_cast<int32_t>(_client.state()), std::memory_order_relaxed);
    _last_tls_error.store(static_cast<int32_t>(tls_error), std::memory_order_relaxed);
    _client.disconnect();
    return false;
  }
  _last_connect_error.store(MQTT_CONNECTED, std::memory_order_relaxed);
  _last_tls_error.store(0, std::memory_order_relaxed);
  _client.publish(_topic, "online", true);
  if (_had_connection) {
    _reconnects.fetch_add(1, std::memory_order_relaxed);
  }
  _had_connection = true;
  _session_settings = settings;
  _was_running = false;
  _blocked_reported = false;
  _next_attempt_ms = now_ms;
  return true;
}

void MqttPublisher::makeTopic(char* out, size_t capacity, const mqtt::MqttSettings& settings,
                              const char* suffix) const noexcept {
  std::snprintf(out, capacity, "%s/%s/%s", settings.root_topic, settings.device_id, suffix);
}

bool MqttPublisher::publishStatus() noexcept {
  const web::StatusSnapshot snapshot = _store.copy();
  size_t length = 0;
  if (!web::formatStatusJson(snapshot, _payload, sizeof(_payload), length)) {
    _publish_failures.fetch_add(1, std::memory_order_relaxed);
    return false;
  }
  mqtt::MqttSettings settings{};
  portENTER_CRITICAL(&_settings_mux);
  settings = _settings;
  portEXIT_CRITICAL(&_settings_mux);
  makeTopic(_topic, sizeof(_topic), settings, "status");
  const bool published = _client.publish(_topic, reinterpret_cast<const uint8_t*>(_payload),
                                         static_cast<unsigned int>(length), true);
  if (!published) {
    _publish_failures.fetch_add(1, std::memory_order_relaxed);
    return false;
  }
  _last_publish_ms.store(millis(), std::memory_order_relaxed);

  return true;
}

void MqttPublisher::observeSnapshot(const web::StatusSnapshot& snapshot) noexcept {
  const uint32_t now_ms = snapshot.uptime_ms;
  const bool running = snapshot.pump_phase == pump::PumpPhase::kRunning;
  if (running && !_was_running) {
    queueEvent(snapshot, "pump", "pump_started");
  } else if (!running && _was_running) {
    queueEvent(snapshot, "pump", "pump_stopped", nullptr, snapshot.pump_last_run_ms, true);
  }
  _was_running = running;
  if (!snapshot.watering_allowed && snapshot.water_window_open && !_blocked_reported) {
    const char* reason =
        snapshot.alarm_low_level
            ? "low_level_latched"
            : (snapshot.i2c_critical
                   ? "critical_i2c"
                   : (!snapshot.time_reliable ? "time_unreliable" : "watering_not_allowed"));
    queueEvent(snapshot, "pump", "pump_blocked", reason);
    _blocked_reported = true;
  }
  if (snapshot.watering_allowed) {
    _blocked_reported = false;
  }

  if (!_load_states_initialized) {
    _load_states_initialized = true;
    _last_light_on = snapshot.load_light;
    _last_heater_on = snapshot.load_heater;
    _last_compressor_on = snapshot.load_compressor;
    _light_started_ms = now_ms;
    _heater_started_ms = now_ms;
    _compressor_started_ms = now_ms;
    return;
  }

  if (snapshot.load_light != _last_light_on) {
    if (snapshot.load_light) {
      _light_started_ms = now_ms;
      queueEvent(snapshot, "light", "light_on");
    } else {
      queueEvent(snapshot, "light", "light_off", nullptr,
                 static_cast<uint32_t>(now_ms - _light_started_ms), true);
    }
    _last_light_on = snapshot.load_light;
  }
  if (snapshot.load_heater != _last_heater_on) {
    if (snapshot.load_heater) {
      _heater_started_ms = now_ms;
      queueEvent(snapshot, "heater", "heater_on");
    } else {
      queueEvent(snapshot, "heater", "heater_off", nullptr,
                 static_cast<uint32_t>(now_ms - _heater_started_ms), true);
    }
    _last_heater_on = snapshot.load_heater;
  }
  if (snapshot.load_compressor != _last_compressor_on) {
    if (snapshot.load_compressor) {
      _compressor_started_ms = now_ms;
      queueEvent(snapshot, "compressor", "compressor_on");
    } else {
      queueEvent(snapshot, "compressor", "compressor_off", nullptr,
                 static_cast<uint32_t>(now_ms - _compressor_started_ms), true);
    }
    _last_compressor_on = snapshot.load_compressor;
  }
}

bool MqttPublisher::queueEvent(const web::StatusSnapshot& snapshot, const char* category,
                               const char* type, const char* reason, uint32_t duration_ms,
                               bool has_duration) noexcept {
  if (_event_queue_count >= kEventQueueCapacity) {
    _event_queue_head = static_cast<uint8_t>((_event_queue_head + 1U) % kEventQueueCapacity);
    --_event_queue_count;
    _publish_failures.fetch_add(1, std::memory_order_relaxed);
  }
  const uint8_t index =
      static_cast<uint8_t>((_event_queue_head + _event_queue_count) % kEventQueueCapacity);
  EventRecord& event = _event_queue[index];
  std::memset(&event, 0, sizeof(event));
  std::snprintf(event.category, sizeof(event.category), "%s", category);
  std::snprintf(event.type, sizeof(event.type), "%s", type);
  if (reason != nullptr) {
    std::snprintf(event.reason, sizeof(event.reason), "%s", reason);
    event.has_reason = true;
  }
  event.event_id = ++_event_id;
  event.uptime_ms = snapshot.uptime_ms;
  event.local_seconds =
      snapshot.time_reliable
          ? time::toEpochSeconds({snapshot.year, snapshot.month, snapshot.day, snapshot.hour,
                                  snapshot.minute, snapshot.second})
          : 0;
  event.year = snapshot.year;
  event.month = snapshot.month;
  event.day = snapshot.day;
  event.hour = snapshot.hour;
  event.minute = snapshot.minute;
  event.second = snapshot.second;
  event.duration_ms = duration_ms;
  event.time_reliable = snapshot.time_reliable;
  event.has_duration = has_duration;
  ++_event_queue_count;
  return true;
}

bool MqttPublisher::publishQueuedEvent() noexcept {
  if (_event_queue_count == 0 || !_client.connected()) {
    return true;
  }
  mqtt::MqttSettings settings{};
  portENTER_CRITICAL(&_settings_mux);
  settings = _settings;
  portEXIT_CRITICAL(&_settings_mux);
  const EventRecord& event = _event_queue[_event_queue_head];
  int written = std::snprintf(
      _payload, sizeof(_payload),
      "{\"schema_version\":1,\"event_id\":%lu,\"boot_id\":%lu,\"device_id\":\"%s\",\"type\":\"%s\","
      "\"uptime_ms\":%lu,\"local\":\"%04u-%02u-%02uT%02u:%02u:%02u\","
      "\"local_seconds\":%lu,\"time_reliable\":%s",
      static_cast<unsigned long>(event.event_id), static_cast<unsigned long>(_boot_id),
      settings.device_id, event.type, static_cast<unsigned long>(event.uptime_ms),
      static_cast<unsigned>(event.year), static_cast<unsigned>(event.month),
      static_cast<unsigned>(event.day), static_cast<unsigned>(event.hour),
      static_cast<unsigned>(event.minute), static_cast<unsigned>(event.second),
      static_cast<unsigned long>(event.local_seconds), event.time_reliable ? "true" : "false");
  if (written <= 0 || static_cast<size_t>(written) >= sizeof(_payload)) {
    _publish_failures.fetch_add(1, std::memory_order_relaxed);
    return false;
  }
  size_t offset = static_cast<size_t>(written);
  if (event.has_duration) {
    written = std::snprintf(_payload + offset, sizeof(_payload) - offset, ",\"duration_ms\":%lu",
                            static_cast<unsigned long>(event.duration_ms));
    if (written <= 0 || static_cast<size_t>(written) >= sizeof(_payload) - offset) {
      _publish_failures.fetch_add(1, std::memory_order_relaxed);
      return false;
    }
    offset += static_cast<size_t>(written);
  }
  if (event.has_reason) {
    written = std::snprintf(_payload + offset, sizeof(_payload) - offset, ",\"reason\":\"%s\"",
                            event.reason);
    if (written <= 0 || static_cast<size_t>(written) >= sizeof(_payload) - offset) {
      _publish_failures.fetch_add(1, std::memory_order_relaxed);
      return false;
    }
    offset += static_cast<size_t>(written);
  }
  written = std::snprintf(_payload + offset, sizeof(_payload) - offset, "}");
  if (written <= 0 || static_cast<size_t>(written) >= sizeof(_payload) - offset) {
    _publish_failures.fetch_add(1, std::memory_order_relaxed);
    return false;
  }
  makeTopic(_topic, sizeof(_topic), settings, "events/");
  const size_t topic_length = std::strlen(_topic);
  std::snprintf(_topic + topic_length, sizeof(_topic) - topic_length, "%s", event.category);
  const bool published =
      _client.publish(_topic, reinterpret_cast<const uint8_t*>(_payload),
                      static_cast<unsigned int>(std::strlen(_payload)), 1, false);
  if (published) {
    _event_queue_head = static_cast<uint8_t>((_event_queue_head + 1U) % kEventQueueCapacity);
    --_event_queue_count;
  } else {
    _publish_failures.fetch_add(1, std::memory_order_relaxed);
  }
  return published;
}

}  // namespace net
}  // namespace hydro