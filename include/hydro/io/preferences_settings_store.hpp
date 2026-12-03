#pragma once

#include <Preferences.h>
#include <cstddef>
#include <cstdint>

#include "hydro/io/settings_store.hpp"

namespace hydro {
namespace io {

/// @brief Значения по умолчанию для раздела NVS и ключа блока.
///
/// @details Константы с внутренней линковкой: не требуют определения в .cpp и
/// не дают ошибок компоновки при использовании в качестве аргументов.
namespace store_defaults {
constexpr char kNamespace[] = "hydro";
constexpr char kKey[] = "settings";
}  // namespace store_defaults

/// @brief Хранилище блока настроек в NVS через Arduino Preferences.
///
/// @details Один ключ на весь блок: настройки всегда пишутся целиком, поэтому
/// «полузаписи» невозможны (план §10.2). Класс не проверяет содержимое блока —
/// это делает hydro::settings.
class PreferencesSettingsStore final : public SettingsStore {
public:
  /// @brief Создать хранилище.
  /// @param name_space Раздел NVS.
  explicit PreferencesSettingsStore(const char* name_space = store_defaults::kNamespace) noexcept;

  /// @brief Открыть раздел NVS. Без этого чтение и запись возвращают ошибку.
  /// @param read_only Открыть только для чтения.
  /// @return true при успехе.
  bool begin(bool read_only = false);

  StoreReadStatus read(uint8_t* out, size_t capacity, size_t& out_length) override;
  bool write(const uint8_t* data, size_t length) override;
  bool erase() override;

  /// @brief Признак открытого раздела.
  [[nodiscard]] bool isOpen() const noexcept { return _opened; }

private:
  Preferences _prefs;
  const char* _namespace_name;
  bool _opened;
};

}  // namespace io
}  // namespace hydro