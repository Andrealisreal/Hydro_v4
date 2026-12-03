#pragma once

#include <cstddef>
#include <cstdint>

#include "hydro/log/log_record.hpp"

namespace hydro {
namespace io {

/// @brief Хранилище файла журнала.
///
/// @details Файловый приёмник работает только через этот интерфейс, поэтому
/// пакетная запись и ротация проверяются host-тестами с подставным хранилищем
/// (AGENTS.md §1: ввод-вывод — за адаптерами).
class JournalStorage {
public:
  virtual ~JournalStorage() {}

  /// @brief Открыть текущий файл журнала для добавления.
  /// @return false, если файл недоступен.
  virtual bool open() = 0;

  /// @brief Размер текущего файла, байт.
  [[nodiscard]] virtual uint32_t size() = 0;

  /// @brief Дописать байты в конец файла.
  /// @return false при ошибке записи.
  virtual bool append(const uint8_t* data, size_t length) = 0;

  /// @brief Сменить файл: текущий уходит в архив, новый начинается пустым.
  /// @return false при ошибке.
  virtual bool rotate() = 0;
};

/// @brief Чтение файла журнала для страниц `/log` и `/log.bin`.
///
/// @details Читает только цикл управления и задача веба; запись выполняет
/// единственный владелец — файловый приёмник.
class JournalReader {
public:
  virtual ~JournalReader() {}

  /// @brief Прочитать последние записи файла.
  /// @param out Буфер записей.
  /// @param capacity Ёмкость буфера в записях.
  /// @param count Сколько записей прочитано.
  /// @return false, если файл недоступен.
  virtual bool readTail(log::LogRecord* out, uint8_t capacity, uint8_t& count) = 0;

  /// @brief Размер текущего файла, байт; 0, если файл недоступен.
  [[nodiscard]] virtual uint32_t bytes() = 0;

  /// @brief Прочитать файл целиком.
  /// @param out Буфер байт.
  /// @param capacity Размер буфера, байт.
  /// @param length Сколько байт прочитано.
  /// @return false, если файл недоступен или не помещается в буфер.
  virtual bool readAll(uint8_t* out, size_t capacity, size_t& length) = 0;
};

}  // namespace io
}  // namespace hydro