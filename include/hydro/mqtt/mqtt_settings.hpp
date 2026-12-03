#pragma once

#include <cstddef>
#include <cstdint>

namespace hydro {
namespace mqtt {

/// @brief Версия блока MQTT-настроек.
constexpr uint16_t kSchemaVersion = 1;

/// @brief Размеры текстовых полей MQTT-настроек с завершающим нулём.
constexpr size_t kHostLength = 96;
constexpr size_t kUsernameLength = 64;
constexpr size_t kPasswordLength = 64;
constexpr size_t kDeviceIdLength = 32;
constexpr size_t kRootTopicLength = 96;

/// @brief Порт MQTT TLS по умолчанию.
constexpr uint16_t kDefaultTlsPort = 8883;

/// @brief Поля MQTT-настроек, используемые в сообщениях веб-формы.
enum class FieldId : uint8_t {
  kNone = 0,
  kSchemaVersion,
  kEnabled,
  kHost,
  kPort,
  kUsername,
  kPassword,
  kDeviceId,
  kRootTopic,
};

/// @brief Исход проверки MQTT-настроек.
struct ValidationResult {
  FieldId field;

  /// @brief Проверка пройдена.
  [[nodiscard]] bool ok() const noexcept { return field == FieldId::kNone; }
};

/// @brief Набор параметров подключения ESP32 к MQTT-брокеру.
///
/// @details Пароль хранится только в отдельном NVS-блоке и никогда не
/// сериализуется в HTTP status JSON или MQTT-сообщения. TLS обязателен: режим
/// без шифрования намеренно отсутствует в модели.
struct MqttSettings {
  uint16_t schema_version;
  bool enabled;
  uint16_t port;
  char host[kHostLength];
  char username[kUsernameLength];
  char password[kPasswordLength];
  char device_id[kDeviceIdLength];
  char root_topic[kRootTopicLength];
};

/// @brief Значения по умолчанию: MQTT выключен до явного включения оператором.
constexpr MqttSettings kDefaults = {kSchemaVersion, false,  kDefaultTlsPort, "", "", "",
                                    "hydro",        "hydro"};

/// @brief Состояние MQTT-подключения.
enum class ConnectionState : uint8_t {
  kDisabled = 0,
  kWaitingForWifi,
  kConnecting,
  kConnected,
  kBackoff,
};

/// @brief Текстовое имя состояния MQTT.
[[nodiscard]] const char* toString(ConnectionState state) noexcept;

/// @brief Текстовое имя поля для журнала.
/// @param field Поле MQTT-настроек.
/// @return Стабильное имя поля.
[[nodiscard]] const char* fieldName(FieldId field) noexcept;

/// @brief Проверить MQTT-настройки.
///
/// @details При выключенном MQTT адрес и логин могут быть пустыми, чтобы
/// устройство можно было прошить и эксплуатировать без брокера. При включении
/// обязательны адрес, порт, идентификатор и корневой топик. Пароль может быть
/// пустым только для брокера с анонимным доступом.
///
/// @param settings Кандидат на сохранение.
/// @return Первое неверное поле либо `kNone`.
[[nodiscard]] ValidationResult validate(const MqttSettings& settings) noexcept;

/// @brief Полное сравнение настроек, включая пароль.
[[nodiscard]] bool operator==(const MqttSettings& lhs, const MqttSettings& rhs) noexcept;

/// @brief Обратное сравнение настроек.
[[nodiscard]] bool operator!=(const MqttSettings& lhs, const MqttSettings& rhs) noexcept;

}  // namespace mqtt
}  // namespace hydro