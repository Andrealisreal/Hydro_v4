#pragma once

#include <atomic>
#include <cstdint>

#include "hydro/mqtt/mqtt_manager.hpp"

namespace hydro {
namespace web {

/// @brief Результат применения MQTT-заявки.
struct MqttResult {
  uint32_t sequence;
  mqtt::ApplyStatus status;
  mqtt::FieldId field;
};

/// @brief Однослотовый обмен MQTT-настройками между вебом и loop().
class MqttMailbox final {
public:
  /// @brief Положить заявку.
  bool submit(const mqtt::MqttSettings& candidate, uint32_t& sequence) noexcept;

  /// @brief Забрать заявку из loop().
  bool take(mqtt::MqttSettings& candidate, uint32_t& sequence) noexcept;

  /// @brief Опубликовать результат.
  void publishResult(const MqttResult& result) noexcept;

  /// @brief Забрать результат своей заявки.
  bool takeResult(uint32_t sequence, MqttResult& result) noexcept;

private:
  void lock() const noexcept;
  void unlock() const noexcept;

  mutable std::atomic<bool> _busy{false};
  bool _has_request = false;
  mqtt::MqttSettings _request = mqtt::kDefaults;
  uint32_t _request_sequence = 0;
  uint32_t _next_sequence = 1;
  bool _has_result = false;
  MqttResult _result{};
};

}  // namespace web
}  // namespace hydro