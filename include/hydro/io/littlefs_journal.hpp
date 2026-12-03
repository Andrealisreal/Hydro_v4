#pragma once

#include <cstddef>
#include <cstdint>

#include "hydro/io/journal_storage.hpp"

namespace hydro {
namespace io {

/// @brief Файл журнала в LittleFS: запись и чтение (этап P12).
///
/// @details Пути фиксированы: текущий файл и один архив. Два файла ограничивают
/// расход Flash и дают историю за прошлый период.
///
/// Запись выполняет только цикл управления (файловый приёмник журнала).
/// Чтение возможно из задачи веба: виртуальная файловая система ESP-IDF
/// сериализует доступ, поэтому одновременное чтение и дозапись не портят файл.
class LittleFsJournal : public JournalStorage, public JournalReader {
public:
  /// @brief Путь текущего файла.
  static constexpr const char* kCurrentPath = "/log/current.bin";

  /// @brief Путь архива: сюда уходит предыдущий файл при ротации.
  static constexpr const char* kArchivePath = "/log/archive.bin";

  /// @brief Смонтировать файловую систему.
  /// @param format_on_fail Форматировать при неудачном монтировании.
  /// @return false, если файловая система недоступна.
  bool mount(bool format_on_fail) noexcept;

  /// @brief Файловая система смонтирована.
  [[nodiscard]] bool isMounted() const noexcept { return _mounted; }

  /// @brief Сколько байт свободно в файловой системе.
  [[nodiscard]] uint32_t freeBytes() const noexcept;

  // JournalStorage.
  bool open() override;
  [[nodiscard]] uint32_t size() override;
  bool append(const uint8_t* data, size_t length) override;
  bool rotate() override;

  // JournalReader.
  bool readTail(log::LogRecord* out, uint8_t capacity, uint8_t& count) override;
  [[nodiscard]] uint32_t bytes() override;
  bool readAll(uint8_t* out, size_t capacity, size_t& length) override;

private:
  bool _mounted = false;
};

}  // namespace io
}  // namespace hydro