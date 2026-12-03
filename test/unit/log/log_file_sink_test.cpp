#include "hydro/log/log_file_sink.hpp"

#include "test_framework.h"

namespace {

using hydro::io::JournalStorage;
using hydro::log::FileLogSink;
using hydro::log::kJournalBatchRecords;
using hydro::log::kJournalFileBytes;
using hydro::log::kJournalFlushMs;
using hydro::log::LogRecord;
using hydro::log::needsRotation;

/// @brief Подставное хранилище: считает операции и позволяет ломать запись.
class FakeStorage : public JournalStorage {
public:
  bool open() override {
    ++opens;
    return open_ok;
  }

  [[nodiscard]] uint32_t size() override { return bytes; }

  bool append(const uint8_t* data, size_t length) override {
    (void)data;
    if (!append_ok) {
      return false;
    }
    bytes += static_cast<uint32_t>(length);
    appended_bytes += static_cast<uint32_t>(length);
    ++appends;
    return true;
  }

  bool rotate() override {
    if (!rotate_ok) {
      return false;
    }
    ++rotations;
    bytes = 0;
    return true;
  }

  bool open_ok = true;
  bool append_ok = true;
  bool rotate_ok = true;
  uint32_t bytes = 0;
  uint32_t appended_bytes = 0;
  uint32_t opens = 0;
  uint32_t appends = 0;
  uint32_t rotations = 0;
};

LogRecord recordAt(uint32_t time_ms) {
  LogRecord record{};
  record.time_ms = time_ms;
  record.code = 0x0100;
  record.value = 0;
  return record;
}

}  // namespace

HYDRO_TEST(JournalRotation, EmptyFile_neverRotates) {
  // Пустой файл ротации не требует: иначе она зациклится и ничего не запишет.
  HYDRO_CHECK(!needsRotation(0, kJournalFileBytes, kJournalFileBytes));
}

HYDRO_TEST(JournalRotation, FitsWithRoom_noRotation) {
  HYDRO_CHECK(!needsRotation(1000, 64, kJournalFileBytes));
}

HYDRO_TEST(JournalRotation, ExactlyAtLimit_noRotation) {
  HYDRO_CHECK(!needsRotation(kJournalFileBytes - 64, 64, kJournalFileBytes));
}

HYDRO_TEST(JournalRotation, OverLimit_rotates) {
  HYDRO_CHECK(needsRotation(kJournalFileBytes - 63, 64, kJournalFileBytes));
}

HYDRO_TEST(JournalRotation, ZeroLimit_disablesRotation) {
  HYDRO_CHECK(!needsRotation(100, 64, 0));
}

HYDRO_TEST(FileLogSink, Begin_opensStorage) {
  FakeStorage storage;
  FileLogSink sink(storage);
  HYDRO_CHECK(sink.begin());
  HYDRO_CHECK_EQ(storage.opens, 1);
}

HYDRO_TEST(FileLogSink, BeginFailure_marksNotReady) {
  FakeStorage storage;
  storage.open_ok = false;
  FileLogSink sink(storage);
  HYDRO_CHECK(!sink.begin());
}

HYDRO_TEST(FileLogSink, Records_areBatched) {
  FakeStorage storage;
  FileLogSink sink(storage);
  HYDRO_CHECK(sink.begin());

  for (uint8_t index = 0; index + 1 < kJournalBatchRecords; ++index) {
    sink.writeRecord(recordAt(index));
  }
  // Неполный пакет на диск не пишется.
  HYDRO_CHECK_EQ(storage.appends, 0);
  HYDRO_CHECK(sink.hasPending());

  sink.writeRecord(recordAt(kJournalBatchRecords));
  HYDRO_CHECK_EQ(storage.appends, 1);
  HYDRO_CHECK_EQ(storage.appended_bytes, kJournalBatchRecords * hydro::log::kLogRecordSize);
  HYDRO_CHECK(!sink.hasPending());
}

HYDRO_TEST(FileLogSink, FlushBeforeTimeout_keepsBatch) {
  FakeStorage storage;
  FileLogSink sink(storage);
  HYDRO_CHECK(sink.begin());
  sink.writeRecord(recordAt(1000));

  sink.flush(1000 + kJournalFlushMs - 1);
  HYDRO_CHECK_EQ(storage.appends, 0);
}

HYDRO_TEST(FileLogSink, FlushAfterTimeout_writesBatch) {
  FakeStorage storage;
  FileLogSink sink(storage);
  HYDRO_CHECK(sink.begin());
  sink.writeRecord(recordAt(1000));

  sink.flush(1000 + kJournalFlushMs);
  HYDRO_CHECK_EQ(storage.appends, 1);
  HYDRO_CHECK_EQ(sink.writtenRecords(), 1);
}

HYDRO_TEST(FileLogSink, FlushWithoutPending_doesNothing) {
  FakeStorage storage;
  FileLogSink sink(storage);
  HYDRO_CHECK(sink.begin());
  sink.flush(100000);
  HYDRO_CHECK_EQ(storage.appends, 0);
}

HYDRO_TEST(FileLogSink, FullFile_rotatesBeforeAppend) {
  FakeStorage storage;
  storage.bytes = kJournalFileBytes - 8;
  FileLogSink sink(storage);
  HYDRO_CHECK(sink.begin());

  for (uint8_t index = 0; index < kJournalBatchRecords; ++index) {
    sink.writeRecord(recordAt(index));
  }
  HYDRO_CHECK_EQ(storage.rotations, 1);
  HYDRO_CHECK_EQ(storage.appends, 1);
  HYDRO_CHECK_EQ(sink.rotationCount(), 1);
}

HYDRO_TEST(FileLogSink, AppendFailure_countsDropped) {
  FakeStorage storage;
  storage.append_ok = false;
  FileLogSink sink(storage);
  HYDRO_CHECK(sink.begin());

  for (uint8_t index = 0; index < kJournalBatchRecords; ++index) {
    sink.writeRecord(recordAt(index));
  }
  HYDRO_CHECK_EQ(sink.droppedRecords(), kJournalBatchRecords);
  HYDRO_CHECK_EQ(sink.writtenRecords(), 0);
}

HYDRO_TEST(FileLogSink, RotateFailure_countsDropped) {
  FakeStorage storage;
  storage.bytes = kJournalFileBytes;
  storage.rotate_ok = false;
  FileLogSink sink(storage);
  HYDRO_CHECK(sink.begin());

  for (uint8_t index = 0; index < kJournalBatchRecords; ++index) {
    sink.writeRecord(recordAt(index));
  }
  HYDRO_CHECK_EQ(sink.droppedRecords(), kJournalBatchRecords);
  HYDRO_CHECK_EQ(storage.appends, 0);
}

HYDRO_TEST(FileLogSink, WithoutBegin_everyRecordDropped) {
  FakeStorage storage;
  FileLogSink sink(storage);
  sink.writeRecord(recordAt(0));
  sink.writeRecord(recordAt(1));
  HYDRO_CHECK_EQ(sink.droppedRecords(), 2);
  HYDRO_CHECK(!sink.hasPending());
}

HYDRO_TEST(FileLogSink, TextLines_areIgnored) {
  FakeStorage storage;
  FileLogSink sink(storage);
  HYDRO_CHECK(sink.begin());
  sink.write("[    1 ms] boot\n", 16);
  HYDRO_CHECK_EQ(storage.appends, 0);
  HYDRO_CHECK(!sink.hasPending());
}

HYDRO_TEST(FileLogSink, Counters_startAtZero) {
  FakeStorage storage;
  FileLogSink sink(storage);
  HYDRO_CHECK_EQ(sink.droppedRecords(), 0);
  HYDRO_CHECK_EQ(sink.writtenRecords(), 0);
  HYDRO_CHECK_EQ(sink.rotationCount(), 0);
  HYDRO_CHECK(!sink.hasPending());
}