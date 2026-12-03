#include "hydro/log/log_manager.hpp"

#include <string>
#include <vector>

#include "test_framework.h"

using hydro::log::EventCode;
using hydro::log::kMaxSinks;
using hydro::log::kRepeatSuppressMs;
using hydro::log::LogManager;
using hydro::log::LogSink;

namespace {

/// @brief Приёмник, запоминающий строки: заменяет Serial и Telnet в тестах.
class FakeSink : public LogSink {
public:
  void write(const char* line, uint16_t length) override {
    lines.push_back(std::string(line, length));
  }

  std::string joined() const {
    std::string all;
    for (std::size_t i = 0; i < lines.size(); ++i) {
      all += lines[i];
    }
    return all;
  }

  std::vector<std::string> lines;
};

}  // namespace

HYDRO_TEST(LogManager, Log_first_event_is_stored_and_written) {
  LogManager manager;
  FakeSink sink;
  HYDRO_CHECK(manager.addSink(&sink));

  HYDRO_CHECK(manager.log(1000, EventCode::kBoot));
  HYDRO_CHECK_EQ(manager.ring().size(), 1);
  HYDRO_CHECK_EQ(sink.lines.size(), 1);
  HYDRO_CHECK(sink.lines[0].find("boot") != std::string::npos);
  HYDRO_CHECK(sink.lines[0].find('\n') != std::string::npos);
}

HYDRO_TEST(LogManager, Log_repeated_event_inside_window_is_suppressed) {
  LogManager manager;
  FakeSink sink;
  manager.addSink(&sink);

  HYDRO_CHECK(manager.log(1000, EventCode::kPumpOn, 4095));
  HYDRO_CHECK(!manager.log(1500, EventCode::kPumpOn, 4095));
  HYDRO_CHECK_EQ(manager.ring().size(), 1);
  HYDRO_CHECK_EQ(manager.suppressedTotal(), 1);
  HYDRO_CHECK_EQ(sink.lines.size(), 1);
}

HYDRO_TEST(LogManager, Log_repeated_event_after_window_is_written) {
  LogManager manager;
  FakeSink sink;
  manager.addSink(&sink);

  HYDRO_CHECK(manager.log(1000, EventCode::kPumpOn, 4095));
  // Ровно на границе окна повтор уже считается новым событием.
  HYDRO_CHECK(manager.log(1000 + kRepeatSuppressMs, EventCode::kPumpOn, 4095));
  HYDRO_CHECK_EQ(manager.ring().size(), 2);
}

HYDRO_TEST(LogManager, Log_same_code_with_new_value_is_written) {
  LogManager manager;
  FakeSink sink;
  manager.addSink(&sink);

  HYDRO_CHECK(manager.log(1000, EventCode::kPumpOn, 2048));
  // Другая скважность — другое событие, подавлять его нельзя.
  HYDRO_CHECK(manager.log(1010, EventCode::kPumpOn, 4095));
  HYDRO_CHECK_EQ(manager.ring().size(), 2);
}

HYDRO_TEST(LogManager, Log_different_codes_inside_window_both_written) {
  LogManager manager;
  FakeSink sink;
  manager.addSink(&sink);

  HYDRO_CHECK(manager.log(1000, EventCode::kLightOn));
  HYDRO_CHECK(manager.log(1000, EventCode::kFanOn));
  HYDRO_CHECK_EQ(manager.ring().size(), 2);
  HYDRO_CHECK_EQ(manager.suppressedTotal(), 0);
}

HYDRO_TEST(LogManager, Log_suppression_survives_millis_overflow) {
  LogManager manager;
  FakeSink sink;
  manager.addSink(&sink);

  const uint32_t near_wrap = 0xFFFFFF00u;
  HYDRO_CHECK(manager.log(near_wrap, EventCode::kPumpOn, 1));
  // Через границу millis(): разница мала, значит повтор ещё внутри окна.
  HYDRO_CHECK(!manager.log(static_cast<uint32_t>(near_wrap + 100), EventCode::kPumpOn, 1));
  // А через 2 секунды после переполнения — уже новое событие.
  HYDRO_CHECK(manager.log(static_cast<uint32_t>(near_wrap + 2000), EventCode::kPumpOn, 1));
}

HYDRO_TEST(LogManager, Log_event_without_value_ignores_argument) {
  LogManager manager;
  FakeSink sink;
  manager.addSink(&sink);

  manager.log(10, EventCode::kLightOn, 1234);
  HYDRO_CHECK_EQ(manager.ring().at(0).value, 0);
  HYDRO_CHECK(sink.lines[0].find("1234") == std::string::npos);
}

HYDRO_TEST(LogManager, Log_writes_to_all_sinks) {
  LogManager manager;
  FakeSink first;
  FakeSink second;
  HYDRO_CHECK(manager.addSink(&first));
  HYDRO_CHECK(manager.addSink(&second));

  manager.log(5, EventCode::kBoot);
  HYDRO_CHECK_EQ(first.lines.size(), 1);
  HYDRO_CHECK_EQ(second.lines.size(), 1);
  HYDRO_CHECK_STREQ(first.joined(), second.joined());
}

HYDRO_TEST(LogManager, AddSink_rejects_overflow_and_null) {
  LogManager manager;
  FakeSink sinks[kMaxSinks + 1];
  HYDRO_CHECK(!manager.addSink(nullptr));
  for (uint8_t i = 0; i < kMaxSinks; ++i) {
    HYDRO_CHECK(manager.addSink(&sinks[i]));
  }
  HYDRO_CHECK(!manager.addSink(&sinks[kMaxSinks]));
}

HYDRO_TEST(LogManager, Log_without_sinks_still_fills_ring) {
  // Журнал не зависит от приёмников: до подключения Telnet события не теряются.
  LogManager manager;
  HYDRO_CHECK(manager.log(1, EventCode::kBoot));
  HYDRO_CHECK_EQ(manager.ring().size(), 1);
}

HYDRO_TEST(LogManager, ResetRepeatFilter_allows_same_event_again) {
  LogManager manager;
  FakeSink sink;
  manager.addSink(&sink);

  HYDRO_CHECK(manager.log(100, EventCode::kHeaterOff));
  HYDRO_CHECK(!manager.log(150, EventCode::kHeaterOff));
  manager.resetRepeatFilter();
  HYDRO_CHECK(manager.log(200, EventCode::kHeaterOff));
  HYDRO_CHECK_EQ(manager.ring().size(), 2);
}

HYDRO_TEST(LogManager, Log_ring_overwrites_and_counts_losses) {
  LogManager manager;
  for (uint16_t i = 0; i < hydro::log::kRingCapacity + 3; ++i) {
    // Каждое событие с новым аргументом, чтобы подавление не мешало.
    manager.log(i, EventCode::kPumpOn, static_cast<int16_t>(i));
  }
  HYDRO_CHECK_EQ(manager.ring().size(), hydro::log::kRingCapacity);
  HYDRO_CHECK_EQ(manager.ring().overwrittenTotal(), 3);
}

/// @brief Журнал ставит на записи местное время, пока часы достоверны.
HYDRO_TEST(LogManager, SetClock_stampsRecords) {
  LogManager manager;
  hydro::time::DateTime local{};
  local.year = 2026;
  local.month = 11;
  local.day = 21;
  local.hour = 18;
  local.minute = 4;
  local.second = 12;

  manager.setClock(true, local);
  manager.log(10, EventCode::kBoot);
  // 848599452 — секунды от 2000-01-01 до 2026-11-21 18:04:12.
  HYDRO_CHECK_EQ(manager.ring().latest().local_seconds, 848599452u);

  manager.resetRepeatFilter();
  manager.setClock(false, local);
  manager.log(20, EventCode::kLightOn);
  HYDRO_CHECK_EQ(manager.ring().latest().local_seconds, 0u);
}
