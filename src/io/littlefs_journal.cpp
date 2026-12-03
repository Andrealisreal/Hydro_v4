#include "hydro/io/littlefs_journal.hpp"

#include <LittleFS.h>

namespace hydro {
namespace io {

bool LittleFsJournal::mount(bool format_on_fail) noexcept {
  if (_mounted) {
    return true;
  }
  _mounted = LittleFS.begin(format_on_fail);
  return _mounted;
}

uint32_t LittleFsJournal::freeBytes() const noexcept {
  if (!_mounted) {
    return 0;
  }
  return static_cast<uint32_t>(LittleFS.totalBytes() - LittleFS.usedBytes());
}

bool LittleFsJournal::open() {
  if (!_mounted) {
    return false;
  }
  // Каталог создаётся один раз: LittleFS не создаёт его автоматически.
  if (!LittleFS.exists("/log")) {
    LittleFS.mkdir("/log");
  }
  return true;
}

uint32_t LittleFsJournal::size() {
  if (!_mounted) {
    return 0;
  }
  File file = LittleFS.open(kCurrentPath, FILE_READ);
  if (!file) {
    return 0;
  }
  const uint32_t length = static_cast<uint32_t>(file.size());
  file.close();
  return length;
}

bool LittleFsJournal::append(const uint8_t* data, size_t length) {
  if (!_mounted || data == nullptr || length == 0) {
    return false;
  }
  File file = LittleFS.open(kCurrentPath, FILE_APPEND);
  if (!file) {
    return false;
  }
  const size_t written = file.write(data, length);
  file.close();
  return written == length;
}

bool LittleFsJournal::rotate() {
  if (!_mounted) {
    return false;
  }
  // Архив перезаписывается: хранится только предыдущий файл.
  if (LittleFS.exists(kArchivePath)) {
    LittleFS.remove(kArchivePath);
  }
  if (LittleFS.exists(kCurrentPath)) {
    if (!LittleFS.rename(kCurrentPath, kArchivePath)) {
      // Переименование не удалось — удаляем текущий, иначе запись продолжится
      // в переполненный файл и ротация будет повторяться бесконечно.
      LittleFS.remove(kCurrentPath);
    }
  }
  return true;
}

bool LittleFsJournal::readTail(log::LogRecord* out, uint8_t capacity, uint8_t& count) {
  count = 0;
  if (!_mounted || out == nullptr || capacity == 0) {
    return false;
  }
  File file = LittleFS.open(kCurrentPath, FILE_READ);
  if (!file) {
    return false;
  }

  const uint32_t record_size = log::kLogRecordSize;
  const uint32_t total = static_cast<uint32_t>(file.size());
  uint32_t records = total / record_size;
  if (records > capacity) {
    records = capacity;
  }
  if (records == 0) {
    file.close();
    return true;
  }

  // Читаем только хвост: странице нужны последние события, а не весь файл.
  const uint32_t offset = total - records * record_size;
  if (!file.seek(offset)) {
    file.close();
    return false;
  }
  const size_t want = static_cast<size_t>(records) * record_size;
  const size_t got = file.read(reinterpret_cast<uint8_t*>(out), want);
  file.close();
  count = static_cast<uint8_t>(got / record_size);
  return count > 0;
}

uint32_t LittleFsJournal::bytes() {
  return size();
}

bool LittleFsJournal::readAll(uint8_t* out, size_t capacity, size_t& length) {
  length = 0;
  if (!_mounted || out == nullptr) {
    return false;
  }
  File file = LittleFS.open(kCurrentPath, FILE_READ);
  if (!file) {
    return false;
  }
  const size_t total = static_cast<size_t>(file.size());
  if (total > capacity) {
    // Отдать часть файла нельзя: потребитель получит обрезанный журнал без
    // признака обрезки. Лучше честный отказ.
    file.close();
    return false;
  }
  length = file.read(out, total);
  file.close();
  return length == total;
}

}  // namespace io
}  // namespace hydro