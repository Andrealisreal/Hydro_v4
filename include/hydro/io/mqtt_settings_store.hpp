#pragma once

#include <Preferences.h>

#include "hydro/io/settings_store.hpp"

namespace hydro {
namespace io {

/// @brief NVS-хранилище отдельного блока MQTT-настроек.
class MqttSettingsStore final : public SettingsStore {
public:
  /// @brief Создать адаптер.
  /// @param name_space Имя отдельного пространства NVS.
  explicit MqttSettingsStore(const char* name_space = "hydro_mqtt") noexcept;

  /// @brief Открыть пространство NVS.
  /// @param read_only Открыть только для чтения.
  /// @return true при успехе.
  bool begin(bool read_only = false);

  StoreReadStatus read(uint8_t* out, size_t capacity, size_t& out_length) override;
  bool write(const uint8_t* data, size_t length) override;
  bool erase() override;

private:
  Preferences _prefs;
  const char* _namespace_name;
  bool _opened;
};

}  // namespace io
}  // namespace hydro