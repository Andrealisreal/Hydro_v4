#pragma once

#include <cstddef>

#include "hydro/mqtt/mqtt_settings.hpp"

namespace hydro {
namespace web {

/// @brief Разобрать форму MQTT-настроек.
///
/// @details Все поля обязательны. Пароль никогда не подставляется страницей:
/// оператор вводит его заново при каждом сохранении. Это исключает передачу
/// секрета обратно в HTML.
[[nodiscard]] bool parseMqttForm(const char* body, size_t length, mqtt::MqttSettings& out,
                                 mqtt::FieldId& failed_field) noexcept;

/// @brief Имя поля формы для сообщения об отказе.
[[nodiscard]] const char* mqttFormFieldName(mqtt::FieldId field) noexcept;

}  // namespace web
}  // namespace hydro