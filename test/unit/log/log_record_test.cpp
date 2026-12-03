#include "hydro/log/log_record.hpp"

#include <cstring>
#include <string>

#include "test_framework.h"

using hydro::log::formatRecord;
using hydro::log::kLogLineSize;
using hydro::log::kLogRecordSize;
using hydro::log::LogRecord;
using hydro::log::resetReasonName;

namespace {

/// @brief Отформатировать запись в строку без завершающего перевода строки.
std::string render(const LogRecord& record) {
  char buffer[kLogLineSize];
  const uint16_t length = formatRecord(record, buffer, sizeof(buffer));
  std::string text(buffer, length);
  while (!text.empty() && text[text.size() - 1] == '\n') {
    text.erase(text.size() - 1);
  }
  return text;
}

}  // namespace

HYDRO_TEST(LogRecord, RecordSize_is_compact) {
  // 12 байт на запись: кольцо из 64 записей занимает 768 байт статической памяти.
  HYDRO_CHECK_EQ(kLogRecordSize, 12);
}

/// @brief Без достоверных часов вместо даты печатается заглушка.
///
/// @details Врать про время нельзя: до синхронизации единственная достоверная
/// опора — миллисекунды от запуска.
HYDRO_TEST(LogRecord, FormatRecord_unknown_time_uses_placeholder) {
  const LogRecord record{123456, static_cast<uint16_t>(hydro::log::EventCode::kPumpOn), 4095, 0};
  HYDRO_CHECK_STREQ(render(record), "[---- -- -- --:--:-- +123456ms] pump/on 4095");
}

/// @brief Местное время из записи печатается как дата и время.
HYDRO_TEST(LogRecord, FormatRecord_local_time_rendered) {
  // 848599452 — секунды от 2000-01-01 до 2026-11-21 18:04:12.
  const LogRecord record{15003, static_cast<uint16_t>(hydro::log::EventCode::kPumpOn), 4095,
                         848599452u};
  HYDRO_CHECK_STREQ(render(record), "[2026-11-21 18:04:12 +15003ms] pump/on 4095");
}

HYDRO_TEST(LogRecord, FormatRecord_event_without_value_omits_argument) {
  const LogRecord record{7, static_cast<uint16_t>(hydro::log::EventCode::kLightOff), 0, 0};
  HYDRO_CHECK_STREQ(render(record), "[---- -- -- --:--:-- +7ms] light/off");
}

HYDRO_TEST(LogRecord, FormatRecord_negative_argument_keeps_sign) {
  const LogRecord record{1, static_cast<uint16_t>(hydro::log::EventCode::kWifiLost), -25, 0};
  HYDRO_CHECK_STREQ(render(record), "[---- -- -- --:--:-- +1ms] wifi/lost -25");
}

HYDRO_TEST(LogRecord, FormatRecord_zero_time_is_valid) {
  const LogRecord record{0, static_cast<uint16_t>(hydro::log::EventCode::kBoot), 0, 0};
  HYDRO_CHECK_STREQ(render(record), "[---- -- -- --:--:-- +0ms] boot");
}

HYDRO_TEST(LogRecord, FormatRecord_max_time_does_not_overflow_buffer) {
  // Переполнение millis(): максимальное значение обязано печататься целиком.
  const LogRecord record{0xFFFFFFFFu, static_cast<uint16_t>(hydro::log::EventCode::kBoot), 0, 0};
  HYDRO_CHECK_STREQ(render(record), "[---- -- -- --:--:-- +4294967295ms] boot");
}

HYDRO_TEST(LogRecord, FormatRecord_unknown_code_is_reported) {
  const LogRecord record{5, 0xFFFF, 0, 0};
  HYDRO_CHECK_STREQ(render(record), "[---- -- -- --:--:-- +5ms] unknown");
}

HYDRO_TEST(LogRecord, FormatRecord_longest_name_fits_buffer) {
  // Самое длинное имя каталога и дата вместе обязаны влезть в kLogLineSize.
  const LogRecord record{0xFFFFFFFFu,
                         static_cast<uint16_t>(hydro::log::EventCode::kHeaterBlockedNoTemp), -32768,
                         848599452u};
  const std::string text = render(record);
  HYDRO_CHECK(text.find("heater/blocked-no-temp") != std::string::npos);
  HYDRO_CHECK(static_cast<uint16_t>(text.size() + 1) <= kLogLineSize);
}

HYDRO_TEST(LogRecord, FormatRecord_small_buffer_returns_zero) {
  char buffer[8];
  const LogRecord record{123456, static_cast<uint16_t>(hydro::log::EventCode::kPumpOn), 1, 0};
  HYDRO_CHECK_EQ(formatRecord(record, buffer, sizeof(buffer)), 0);
  HYDRO_CHECK_EQ(buffer[0], '\0');
}

HYDRO_TEST(LogRecord, FormatRecord_zero_size_buffer_returns_zero) {
  char buffer[1];
  const LogRecord record{1, static_cast<uint16_t>(hydro::log::EventCode::kBoot), 0, 0};
  HYDRO_CHECK_EQ(formatRecord(record, buffer, 0), 0);
}

HYDRO_TEST(LogRecord, ResetReasonName_known_codes_translated) {
  HYDRO_CHECK_STREQ(resetReasonName(1), "power-on");
  HYDRO_CHECK_STREQ(resetReasonName(4), "panic");
  HYDRO_CHECK_STREQ(resetReasonName(9), "brownout");
}

HYDRO_TEST(LogRecord, ResetReasonName_unknown_code_falls_back) {
  HYDRO_CHECK_STREQ(resetReasonName(-1), "unknown");
  HYDRO_CHECK_STREQ(resetReasonName(99), "unknown");
}