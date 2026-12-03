#pragma once

#include "hydro/io/settings_store.hpp"
#include "hydro/settings/codec.hpp"
#include "hydro/settings/settings.hpp"
#include "hydro/settings/validation.hpp"

namespace hydro {
namespace settings {

/// @brief Исход загрузки настроек при старте.
enum class LoadStatus : uint8_t {
  kLoaded = 0,                  ///< Блок прочитан, проверен и принят.
  kDefaultsNoData,              ///< Блока нет: подняты значения по умолчанию.
  kDefaultsReadError,           ///< Ошибка чтения: подняты значения по умолчанию.
  kDefaultsCorrupted,           ///< Блок повреждён: подняты значения по умолчанию.
  kDefaultsUnsupportedVersion,  ///< Чужая версия схемы: подняты значения по умолчанию.
  kDefaultsInvalid,             ///< Блок разобран, но не прошёл проверку диапазонов.
};

/// @brief Исход применения нового набора настроек.
enum class ApplyStatus : uint8_t {
  kApplied = 0,  ///< Набор проверен, записан и введён в работу.
  kUnchanged,    ///< Набор совпадает с текущим: запись не выполнялась.
  kRejected,     ///< Набор отклонён проверкой, текущий не изменён.
  kSaveFailed,   ///< Набор верен, но запись не удалась: текущий не изменён.
};

/// @brief Владелец действующих настроек и их энергонезависимого хранения.
///
/// @details Инварианты (план §3.8):
/// 1. В работу и в хранилище попадает только набор, прошедший validate().
/// 2. Запись выполняется только при фактическом изменении.
/// 3. Если запись не удалась, действующий набор не меняется: иначе после
///    перезапуска значения разошлись бы с ожиданиями оператора.
/// 4. При отсутствии, повреждении или несовместимой версии блока поднимаются
///    значения по умолчанию; повреждённый блок при этом не перезаписывается
///    автоматически.
class SettingsManager {
public:
  /// @brief Создать менеджер поверх хранилища.
  /// @param store Хранилище блока; должно жить дольше менеджера.
  explicit SettingsManager(io::SettingsStore& store) noexcept;

  /// @brief Загрузить настройки из хранилища с откатом на значения по умолчанию.
  /// @return Исход загрузки.
  LoadStatus load() noexcept;

  /// @brief Действующий набор настроек.
  [[nodiscard]] const Settings& current() const noexcept { return _settings; }

  /// @brief Исход последней загрузки.
  [[nodiscard]] LoadStatus loadStatus() const noexcept { return _load_status; }

  /// @brief Проверить, сохранить и ввести в работу новый набор.
  ///
  /// @details Проверяется весь набор целиком: частичного применения нет, поэтому
  /// неверное поле не портит остальные (план §3.8.3).
  ///
  /// @param candidate Предлагаемый набор.
  /// @return Исход применения.
  ApplyStatus apply(const Settings& candidate) noexcept;

  /// @brief Записать действующий набор в хранилище независимо от сравнения.
  ///
  /// @details Нужен, когда блок надо создать заново: при первом включении
  /// (хранилище пусто) или после обнаружения порчи. Обычные изменения идут
  /// через apply(), который сам отсекает запись без изменений.
  ///
  /// @return true при успешной записи.
  bool persist() noexcept;

  /// @brief Поле, на котором набор был отклонён в последнем apply().
  [[nodiscard]] FieldId lastRejectedField() const noexcept { return _last_rejected_field; }

private:
  io::SettingsStore& _store;
  Settings _settings = kDefaults;
  LoadStatus _load_status = LoadStatus::kDefaultsNoData;
  FieldId _last_rejected_field = FieldId::kNone;
  uint8_t _blob[kBlobCapacity] = {};
};

}  // namespace settings
}  // namespace hydro
