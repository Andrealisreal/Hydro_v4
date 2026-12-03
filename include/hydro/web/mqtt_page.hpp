#pragma once

#include <cstddef>

#include "hydro/web/status_snapshot.hpp"

namespace hydro {
namespace web {

/// @brief Размер страницы MQTT-настроек.
constexpr size_t kMqttPageCapacity = 12288;

/// @brief Сформировать вкладку MQTT.
[[nodiscard]] bool formatMqttPage(const StatusSnapshot& snapshot, const char* notice,
                                  bool notice_ok, char* out, size_t capacity,
                                  size_t& length) noexcept;

/// @brief Человекочитаемая подпись MQTT-поля.
[[nodiscard]] const char* mqttFieldLabel(mqtt::FieldId field) noexcept;

/// @brief Сформировать сообщение об отказе MQTT-настройки.
void formatMqttFieldRejection(mqtt::FieldId field, char* out, size_t capacity) noexcept;

}  // namespace web
}  // namespace hydro