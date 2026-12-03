#pragma once

#include <cstddef>
#include <cstdint>

namespace hydro {
namespace io {

/// @brief Исход чтения блока из хранилища.
///
/// @details «Данных нет» и «чтение не удалось» различаются: в первом случае
/// настройки просто ещё не сохранялись, во втором возможна неисправность NVS.
enum class StoreReadStatus : uint8_t {
  kOk = 0,    ///< Блок прочитан.
  kNotFound,  ///< Блок отсутствует.
  kError,     ///< Ошибка чтения или размер не помещается в буфер.
};

/// @brief Абстракция энергонезависимого хранилища блока настроек.
///
/// @details Чистая логика (settings_manager, codec) работает только через этот
/// интерфейс, поэтому проверяется host-тестами с подставной реализацией
/// (AGENTS.md §1: ввод-вывод — за адаптерами).
class SettingsStore {
public:
  virtual ~SettingsStore() {}

  /// @brief Прочитать блок.
  /// @param out Буфер приёма.
  /// @param capacity Размер буфера.
  /// @param out_length Фактическая длина блока.
  /// @return Исход чтения.
  virtual StoreReadStatus read(uint8_t* out, size_t capacity, size_t& out_length) = 0;

  /// @brief Записать блок целиком.
  /// @param data Байты блока.
  /// @param length Длина блока.
  /// @return true при успешной записи.
  virtual bool write(const uint8_t* data, size_t length) = 0;

  /// @brief Удалить блок.
  /// @return true при успешном удалении.
  virtual bool erase() = 0;
};

}  // namespace io
}  // namespace hydro
