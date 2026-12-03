#pragma once

#include <cstdint>

#include "hydro/io/journal_storage.hpp"
#include "hydro/log/log_record.hpp"
#include "hydro/log/log_sink.hpp"

namespace hydro {
namespace log {

/// @brief Предельный размер одного файла журнала, байт.
///
/// @details 8192 байта — до 682 записей по 12 байт. Файл целиком помещается в
/// буфер ответа веб-сервера, поэтому `/log.bin` отдаётся без потоковой передачи.
/// Раздел LittleFS — 128 КБ, два файла (текущий и архив) занимают до 16 КБ.
///
/// @details Значение по умолчанию — 8 КБ. Диагностическая сборка может задать
/// свой предел через `HYDRO_JOURNAL_FILE_BYTES`: опыт длиной 20 минут пишет
/// больше записей, чем вмещает штатный файл, и ротация унесла бы результат в
/// архив, недоступный из веба.
#ifndef HYDRO_JOURNAL_FILE_BYTES
#define HYDRO_JOURNAL_FILE_BYTES 8192
#endif

constexpr uint32_t kJournalFileBytes = HYDRO_JOURNAL_FILE_BYTES;

/// @brief Сколько записей копится перед записью на диск.
///
/// @details 8 записей — 96 байт за одну операцию. Пакетная запись экономит
/// ресурс Flash: каждая запись — отдельная операция над файлом.
constexpr uint8_t kJournalBatchRecords = 8;

/// @brief Предельная задержка перед сбросом неполного пакета, мс.
///
/// @details Последние события должны попасть в файл даже при редком потоке,
/// поэтому неполный пакет сбрасывается по времени.
constexpr uint32_t kJournalFlushMs = 5000;

/// @brief Нужна ли ротация перед добавлением блока.
/// @param current_size Текущий размер файла, байт.
/// @param incoming_bytes Сколько байт будет дописано.
/// @param limit Предельный размер файла, байт.
[[nodiscard]] bool needsRotation(uint32_t current_size, uint32_t incoming_bytes,
                                 uint32_t limit) noexcept;

/// @brief Файловый приёмник журнала: пакетная запись и ротация.
///
/// @details Хранит компактные записи по 12 байт. Пишет пакетами: неполный пакет
/// сбрасывается по таймауту, поэтому редкие события не теряются.
///
/// При переполнении файла выполняется ротация: текущий файл становится
/// архивом, запись продолжается в новый. Отказы записи не останавливают
/// управление: журнал — наблюдатель, счётчик `droppedRecords()` показывает
/// потери.
class FileLogSink : public LogSink {
public:
  /// @brief Создать приёмник.
  /// @param storage Хранилище файла; должно жить дольше приёмника.
  explicit FileLogSink(io::JournalStorage& storage) noexcept;

  /// @brief Открыть файл журнала.
  /// @return false, если файл недоступен: приёмник продолжит считать потери.
  bool begin() noexcept;

  /// @brief Текстовая строка не нужна: в файл идут записи.
  void write(const char* line, uint16_t length) override;

  /// @brief Принять запись в пакет.
  void writeRecord(const LogRecord& record) override;

  /// @brief Сбросить неполный пакет, если истёк таймаут.
  /// @param now_ms Текущее значение millis().
  void flush(uint32_t now_ms) noexcept;

  /// @brief Сбросить неполный пакет немедленно.
  ///
  /// @details Нужен перед перезагрузкой контроллера: иначе последние записи
  /// (например, `service/reboot`) остались бы в RAM и пропали.
  /// @return false, если запись не удалась.
  bool flushNow() noexcept;

  /// @brief Сколько записей не удалось записать.
  [[nodiscard]] uint32_t droppedRecords() const noexcept { return _dropped; }

  /// @brief Сколько раз выполнялась ротация.
  [[nodiscard]] uint32_t rotationCount() const noexcept { return _rotations; }

  /// @brief Сколько записей записано в файл.
  [[nodiscard]] uint32_t writtenRecords() const noexcept { return _written; }

  /// @brief Есть ли записи, ждущие сброса.
  [[nodiscard]] bool hasPending() const noexcept { return _pending > 0; }

private:
  bool writeBatch() noexcept;

  io::JournalStorage& _storage;
  LogRecord _batch[kJournalBatchRecords] = {};
  uint8_t _pending;
  uint32_t _batch_started_ms;
  uint32_t _dropped;
  uint32_t _rotations;
  uint32_t _written;
  bool _ready;
};

}  // namespace log
}  // namespace hydro