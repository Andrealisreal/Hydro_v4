#include "hydro/web/log_page.hpp"

#include <cstdio>
#include <cstring>

#include "test_framework.h"

namespace {

using hydro::log::LogRecord;
using hydro::web::formatLogPage;
using hydro::web::kLogPageCapacity;
using hydro::web::kLogPageRecords;
using hydro::web::StatusSnapshot;

bool contains(const char* text, const char* fragment) {
  return std::strstr(text, fragment) != nullptr;
}

StatusSnapshot makeSnapshot() {
  StatusSnapshot snapshot{};
  std::snprintf(snapshot.firmware, sizeof(snapshot.firmware), "0.1.0");
  std::snprintf(snapshot.web_version, sizeof(snapshot.web_version), "0.2.0");
  std::snprintf(snapshot.ip, sizeof(snapshot.ip), "192.168.31.180");
  return snapshot;
}

LogRecord makeRecord(uint32_t time_ms, hydro::log::EventCode code, int16_t value) {
  LogRecord record{};
  record.time_ms = time_ms;
  record.code = static_cast<uint16_t>(code);
  record.value = value;
  return record;
}

}  // namespace

HYDRO_TEST(LogPage, Format_withRecords_rendersLines) {
  LogRecord records[2] = {
      makeRecord(1000, hydro::log::EventCode::kBoot, 0),
      makeRecord(2000, hydro::log::EventCode::kPumpOn, 4095),
  };
  char buffer[kLogPageCapacity] = {};
  size_t length = 0;
  HYDRO_CHECK(formatLogPage(makeSnapshot(), records, 2, true, 16, buffer, sizeof(buffer), length));

  HYDRO_CHECK(contains(buffer, "boot"));
  HYDRO_CHECK(contains(buffer, "pump/on 4095"));
  HYDRO_CHECK(contains(buffer, "<pre class=\"log\" id=\"v-log-records\">"));
}

HYDRO_TEST(LogPage, Format_withFile_offersBinaryDownload) {
  LogRecord records[1] = {makeRecord(1000, hydro::log::EventCode::kBoot, 0)};
  char buffer[kLogPageCapacity] = {};
  size_t length = 0;
  HYDRO_CHECK(
      formatLogPage(makeSnapshot(), records, 1, true, 4096, buffer, sizeof(buffer), length));
  HYDRO_CHECK(contains(buffer, "href=\"/log.bin\""));
  HYDRO_CHECK(contains(buffer, "прошивка 0.1.0 · веб 0.2.0"));
  HYDRO_CHECK(contains(buffer, "4 КБ"));
}

HYDRO_TEST(LogPage, Format_withoutFile_saysUnavailable) {
  char buffer[kLogPageCapacity] = {};
  size_t length = 0;
  HYDRO_CHECK(formatLogPage(makeSnapshot(), nullptr, 0, false, 0, buffer, sizeof(buffer), length));
  HYDRO_CHECK(contains(buffer, "class=\"bad\">недоступен"));
  HYDRO_CHECK(!contains(buffer, "href=\"/log.bin\""));
  HYDRO_CHECK(contains(buffer, "только в RAM"));
}

HYDRO_TEST(LogPage, Format_emptyFile_explains) {
  char buffer[kLogPageCapacity] = {};
  size_t length = 0;
  HYDRO_CHECK(formatLogPage(makeSnapshot(), nullptr, 0, true, 0, buffer, sizeof(buffer), length));
  HYDRO_CHECK(contains(buffer, "Файл пуст"));
  HYDRO_CHECK(!contains(buffer, "<pre class=\"log\">"));
}

HYDRO_TEST(LogPage, Format_alarmLatched_showsBanner) {
  StatusSnapshot snapshot = makeSnapshot();
  snapshot.alarm_low_level = true;
  char buffer[kLogPageCapacity] = {};
  size_t length = 0;
  HYDRO_CHECK(formatLogPage(snapshot, nullptr, 0, true, 0, buffer, sizeof(buffer), length));
  HYDRO_CHECK(contains(buffer, "АВАРИЯ: низкий уровень жидкости"));
}

HYDRO_TEST(LogPage, Format_page_hasNoExternalResources) {
  char buffer[kLogPageCapacity] = {};
  size_t length = 0;
  HYDRO_CHECK(formatLogPage(makeSnapshot(), nullptr, 0, true, 0, buffer, sizeof(buffer), length));
  HYDRO_CHECK(!contains(buffer, "http://"));
  HYDRO_CHECK(!contains(buffer, "https://"));
  HYDRO_CHECK(contains(buffer, "<script>"));
  HYDRO_CHECK(contains(buffer, "POLL_MS=1000"));
}

HYDRO_TEST(LogPage, Format_page_endsWithClosingHtml) {
  char buffer[kLogPageCapacity] = {};
  size_t length = 0;
  HYDRO_CHECK(formatLogPage(makeSnapshot(), nullptr, 0, true, 0, buffer, sizeof(buffer), length));
  HYDRO_CHECK_EQ(std::strncmp(buffer + length - 8, "</html>\n", 8), 0);
}

HYDRO_TEST(LogPage, Format_fullTail_fitsDocumentedCapacity) {
  // Худший случай: полный хвост записей с максимальными числами.
  LogRecord records[kLogPageRecords] = {};
  for (uint8_t index = 0; index < kLogPageRecords; ++index) {
    records[index] = makeRecord(0xFFFFFFFFu, hydro::log::EventCode::kBootResetReason, -32768);
  }

  char buffer[kLogPageCapacity] = {};
  size_t length = 0;
  HYDRO_CHECK(formatLogPage(makeSnapshot(), records, kLogPageRecords, true, 0xFFFFFFFFu, buffer,
                            sizeof(buffer), length));
  HYDRO_CHECK(length < kLogPageCapacity);
}