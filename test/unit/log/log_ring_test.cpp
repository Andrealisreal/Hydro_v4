#include "hydro/log/log_ring.hpp"

#include "test_framework.h"

using hydro::log::kRingCapacity;
using hydro::log::LogRecord;
using hydro::log::LogRing;

namespace {

LogRecord makeRecord(uint32_t time_ms, uint16_t code, int16_t value = 0) {
  return LogRecord{time_ms, code, value};
}

}  // namespace

HYDRO_TEST(LogRing, Push_into_empty_ring_stores_record) {
  LogRing ring;
  HYDRO_CHECK_EQ(ring.size(), 0);
  HYDRO_CHECK(!ring.push(makeRecord(100, 0x0200)));
  HYDRO_CHECK_EQ(ring.size(), 1);
  HYDRO_CHECK_EQ(ring.at(0).time_ms, 100);
  HYDRO_CHECK_EQ(ring.acceptedTotal(), 1);
  HYDRO_CHECK_EQ(ring.overwrittenTotal(), 0);
}

HYDRO_TEST(LogRing, Push_fills_to_capacity_without_overwrite) {
  LogRing ring;
  for (uint8_t i = 0; i < kRingCapacity; ++i) {
    HYDRO_CHECK(!ring.push(makeRecord(i, 0x0200)));
  }
  HYDRO_CHECK_EQ(ring.size(), kRingCapacity);
  HYDRO_CHECK_EQ(ring.capacity(), kRingCapacity);
  HYDRO_CHECK_EQ(ring.overwrittenTotal(), 0);
  HYDRO_CHECK_EQ(ring.at(0).time_ms, 0);
  HYDRO_CHECK_EQ(ring.at(static_cast<uint8_t>(kRingCapacity - 1)).time_ms,
                 static_cast<uint32_t>(kRingCapacity - 1));
}

HYDRO_TEST(LogRing, Push_beyond_capacity_overwrites_oldest) {
  LogRing ring;
  for (uint16_t i = 0; i < kRingCapacity; ++i) {
    ring.push(makeRecord(i, 0x0200));
  }
  // 65-я запись вытесняет самую старую (time_ms == 0).
  HYDRO_CHECK(ring.push(makeRecord(1000, 0x0200)));
  HYDRO_CHECK_EQ(ring.size(), kRingCapacity);
  HYDRO_CHECK_EQ(ring.overwrittenTotal(), 1);
  HYDRO_CHECK_EQ(ring.at(0).time_ms, 1);
  HYDRO_CHECK_EQ(ring.latest().time_ms, 1000);
}

HYDRO_TEST(LogRing, Push_many_times_keeps_last_capacity_records) {
  LogRing ring;
  const uint32_t total = 1000;
  for (uint32_t i = 0; i < total; ++i) {
    ring.push(makeRecord(i, 0x0200));
  }
  HYDRO_CHECK_EQ(ring.size(), kRingCapacity);
  HYDRO_CHECK_EQ(ring.acceptedTotal(), total);
  HYDRO_CHECK_EQ(ring.overwrittenTotal(), total - kRingCapacity);
  // В кольце обязаны остаться последние записи по порядку.
  for (uint8_t i = 0; i < kRingCapacity; ++i) {
    HYDRO_CHECK_EQ(ring.at(i).time_ms, total - kRingCapacity + i);
  }
}

HYDRO_TEST(LogRing, At_out_of_range_returns_zero_record) {
  LogRing ring;
  ring.push(makeRecord(50, 0x0200));
  HYDRO_CHECK_EQ(ring.at(1).time_ms, 0);
  HYDRO_CHECK_EQ(ring.at(1).code, 0);
  HYDRO_CHECK_EQ(ring.at(kRingCapacity).time_ms, 0);
}

HYDRO_TEST(LogRing, Latest_on_empty_ring_returns_zero_record) {
  LogRing ring;
  HYDRO_CHECK_EQ(ring.latest().time_ms, 0);
  HYDRO_CHECK_EQ(ring.latest().code, 0);
  HYDRO_CHECK_EQ(ring.latest().value, 0);
}

HYDRO_TEST(LogRing, Latest_returns_newest_record) {
  LogRing ring;
  ring.push(makeRecord(10, 0x0200, 1));
  ring.push(makeRecord(20, 0x0300, 2));
  HYDRO_CHECK_EQ(ring.latest().time_ms, 20);
  HYDRO_CHECK_EQ(ring.latest().value, 2);
}

HYDRO_TEST(LogRing, Clear_empties_ring_but_keeps_loss_counters) {
  LogRing ring;
  for (uint16_t i = 0; i < kRingCapacity + 5; ++i) {
    ring.push(makeRecord(i, 0x0200));
  }
  const uint32_t overwritten = ring.overwrittenTotal();
  const uint32_t accepted = ring.acceptedTotal();
  ring.clear();
  HYDRO_CHECK_EQ(ring.size(), 0);
  // Счётчики — про потери, а не про содержимое: очистка их не обнуляет.
  HYDRO_CHECK_EQ(ring.overwrittenTotal(), overwritten);
  HYDRO_CHECK_EQ(ring.acceptedTotal(), accepted);
}

HYDRO_TEST(LogRing, Push_after_clear_starts_from_oldest) {
  LogRing ring;
  for (uint16_t i = 0; i < kRingCapacity; ++i) {
    ring.push(makeRecord(i, 0x0200));
  }
  ring.clear();
  ring.push(makeRecord(500, 0x0300));
  HYDRO_CHECK_EQ(ring.size(), 1);
  HYDRO_CHECK_EQ(ring.at(0).time_ms, 500);
  HYDRO_CHECK_EQ(ring.latest().time_ms, 500);
}

HYDRO_TEST(LogRing, Overwrite_wraps_repeatedly_without_corruption) {
  // Три полных оборота кольца: индексы обязаны оставаться согласованными.
  LogRing ring;
  const uint32_t total = static_cast<uint32_t>(kRingCapacity) * 3 + 7;
  for (uint32_t i = 0; i < total; ++i) {
    ring.push(makeRecord(i, 0x0200));
  }
  HYDRO_CHECK_EQ(ring.size(), kRingCapacity);
  HYDRO_CHECK_EQ(ring.at(0).time_ms, total - kRingCapacity);
  HYDRO_CHECK_EQ(ring.latest().time_ms, total - 1);
  HYDRO_CHECK_EQ(ring.overwrittenTotal(), total - kRingCapacity);
}