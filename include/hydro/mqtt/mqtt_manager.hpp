#pragma once

#include <cstdint>

#include "hydro/io/settings_store.hpp"
#include "hydro/mqtt/mqtt_settings.hpp"

namespace hydro {
namespace mqtt {

/// @brief Исход загрузки MQTT-настроек.
enum class LoadStatus : uint8_t {
  kLoaded = 0,
  kDefaultsNoData,
  kDefaultsReadError,
  kDefaultsCorrupted,
  kDefaultsUnsupportedVersion,
  kDefaultsInvalid,
};

/// @brief Исход применения MQTT-настроек.
enum class ApplyStatus : uint8_t {
  kApplied = 0,
  kUnchanged,
  kRejected,
  kSaveFailed,
};

/// @brief Менеджер отдельного атомарного блока MQTT-настроек.
class MqttSettingsManager final {
public:
  /// @brief Создать менеджер поверх хранилища.
  /// @param store Хранилище, живущее дольше менеджера.
  explicit MqttSettingsManager(io::SettingsStore& store) noexcept;

  /// @brief Загрузить блок с безопасным откатом на выключенный MQTT.
  [[nodiscard]] LoadStatus load() noexcept;

  /// @brief Проверить, записать и сделать набор действующим.
  [[nodiscard]] ApplyStatus apply(const MqttSettings& candidate) noexcept;

  /// @brief Записать текущий набор, например после первого запуска.
  [[nodiscard]] bool persist() noexcept;

  /// @brief Действующие MQTT-настройки.
  [[nodiscard]] const MqttSettings& current() const noexcept { return _settings; }

  /// @brief Последнее отвергнутое поле.
  [[nodiscard]] FieldId lastRejectedField() const noexcept { return _last_rejected_field; }

private:
  io::SettingsStore& _store;
  MqttSettings _settings = kDefaults;
  FieldId _last_rejected_field = FieldId::kNone;
  uint8_t _blob[384] = {};
};

}  // namespace mqtt
}  // namespace hydro