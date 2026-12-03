#include "hydro/log/log_file_sink.hpp"

#include <cstring>

namespace hydro {
namespace log {

bool needsRotation(uint32_t current_size, uint32_t incoming_bytes, uint32_t limit) noexcept {
  if (limit == 0) {
    return false;
  }
  if (current_size == 0) {
    // Пустой файл ротации не требует даже при большом блоке: иначе ротация
    // зациклится и не запишет ничего.
    return false;
  }
  return current_size + incoming_bytes > limit;
}

FileLogSink::FileLogSink(io::JournalStorage& storage) noexcept
    : _storage(storage),
      _pending(0),
      _batch_started_ms(0),
      _dropped(0),
      _rotations(0),
      _written(0),
      _ready(false) {}

bool FileLogSink::begin() noexcept {
  _ready = _storage.open();
  if (!_ready) {
    return false;
  }
  // Файл, записанный прежней версией прошивки, имеет другой размер записи.
  // Читать его новым форматом нельзя: даты и коды поедут, и журнал начнёт
  // врать. Убираем такой файл в архив и начинаем новый.
  if (_storage.size() % kLogRecordSize != 0) {
    if (_storage.rotate()) {
      ++_rotations;
    }
  }
  return true;
}

void FileLogSink::write(const char* line, uint16_t length) {
  // Файл хранит компактные записи: текстовая строка ему не нужна.
  (void)line;
  (void)length;
}

void FileLogSink::writeRecord(const LogRecord& record) {
  if (!_ready) {
    ++_dropped;
    return;
  }
  if (_pending == 0) {
    _batch_started_ms = record.time_ms;
  }
  _batch[_pending] = record;
  ++_pending;
  if (_pending >= kJournalBatchRecords) {
    writeBatch();
  }
}

void FileLogSink::flush(uint32_t now_ms) noexcept {
  if (_pending == 0 || !_ready) {
    return;
  }
  if (static_cast<uint32_t>(now_ms - _batch_started_ms) >= kJournalFlushMs) {
    writeBatch();
  }
}

bool FileLogSink::flushNow() noexcept {
  if (_pending == 0 || !_ready) {
    return true;
  }
  return writeBatch();
}

bool FileLogSink::writeBatch() noexcept {
  const uint8_t count = _pending;
  _pending = 0;
  if (count == 0) {
    return true;
  }

  const uint32_t bytes = static_cast<uint32_t>(count) * kLogRecordSize;
  if (needsRotation(_storage.size(), bytes, kJournalFileBytes)) {
    if (!_storage.rotate()) {
      _dropped += count;
      return false;
    }
    ++_rotations;
  }

  if (!_storage.append(reinterpret_cast<const uint8_t*>(_batch), bytes)) {
    _dropped += count;
    return false;
  }
  _written += count;
  return true;
}

}  // namespace log
}  // namespace hydro