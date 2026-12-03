#include "hydro/net/link_stats.hpp"

#include "test_framework.h"

namespace {

using hydro::net::LinkStats;

/// @brief Старт без связи не считается потерей.
HYDRO_TEST(LinkStatsTests, initialDisconnected_isNotOutage) {
  LinkStats stats;
  stats.update(0, false);
  stats.update(1000, false);
  HYDRO_CHECK_EQ(stats.connectCount(), 0);
  HYDRO_CHECK_EQ(stats.disconnectCount(), 0);
}

/// @brief Первое подключение считается один раз.
HYDRO_TEST(LinkStatsTests, firstConnect_counted) {
  LinkStats stats;
  stats.update(0, false);
  stats.update(500, true);
  stats.update(1500, true);
  HYDRO_CHECK_EQ(stats.connectCount(), 1);
  HYDRO_CHECK_EQ(stats.disconnectCount(), 0);
  HYDRO_CHECK(stats.isConnected());
}

/// @brief Потеря связи после подключения считается потерей.
HYDRO_TEST(LinkStatsTests, disconnectAfterConnect_counted) {
  LinkStats stats;
  stats.update(0, true);
  stats.update(10000, false);
  HYDRO_CHECK_EQ(stats.connectCount(), 1);
  HYDRO_CHECK_EQ(stats.disconnectCount(), 1);
  HYDRO_CHECK(!stats.isConnected());
}

/// @brief Длительность текущей потери растёт со временем.
HYDRO_TEST(LinkStatsTests, currentOutage_grows) {
  LinkStats stats;
  stats.update(0, true);
  stats.update(10000, false);
  HYDRO_CHECK_EQ(stats.currentOutageMs(10000), 0);
  HYDRO_CHECK_EQ(stats.currentOutageMs(40000), 30000);
}

/// @brief Пятиминутная потеря фиксируется как самая длинная.
HYDRO_TEST(LinkStatsTests, fiveMinuteOutage_recorded) {
  LinkStats stats;
  stats.update(0, true);
  stats.update(10000, false);          // потеря началась
  stats.update(10000 + 300000, true);  // связь вернулась через 5 минут

  HYDRO_CHECK_EQ(stats.lastOutageMs(), 300000);
  HYDRO_CHECK_EQ(stats.longestOutageMs(), 300000);
  HYDRO_CHECK_EQ(stats.currentOutageMs(10000 + 300000), 0);
  HYDRO_CHECK_EQ(stats.disconnectCount(), 1);
  HYDRO_CHECK_EQ(stats.connectCount(), 2);
}

/// @brief Самая длинная потеря не уменьшается при короткой следующей.
HYDRO_TEST(LinkStatsTests, longestOutage_keepsMaximum) {
  LinkStats stats;
  stats.update(0, true);
  stats.update(1000, false);
  stats.update(1000 + 60000, true);  // 60 с

  stats.update(62000, false);
  stats.update(62000 + 5000, true);  // 5 с

  HYDRO_CHECK_EQ(stats.lastOutageMs(), 5000);
  HYDRO_CHECK_EQ(stats.longestOutageMs(), 60000);
  HYDRO_CHECK_EQ(stats.disconnectCount(), 2);
}

/// @brief Суммарное время в соединении накапливается по участкам.
HYDRO_TEST(LinkStatsTests, totalConnected_accumulates) {
  LinkStats stats;
  stats.update(0, true);
  stats.update(10000, false);  // 10 с в сети
  stats.update(20000, true);
  stats.update(35000, true);  // ещё 15 с
  HYDRO_CHECK_EQ(stats.totalConnectedMs(35000), 25000);
}

/// @brief Переполнение millis() не искажает длительность потери.
HYDRO_TEST(LinkStatsTests, millisOverflow_keepsOutageCorrect) {
  LinkStats stats;
  const uint32_t start = 0xFFFFFF00u;  // за 256 мс до переполнения
  stats.update(start, true);
  stats.update(start, false);
  stats.update(static_cast<uint32_t>(start + 300000u), true);

  HYDRO_CHECK_EQ(stats.lastOutageMs(), 300000);
}

/// @brief Повторный вызов с тем же состоянием ничего не меняет.
HYDRO_TEST(LinkStatsTests, repeatedSameState_isIdempotent) {
  LinkStats stats;
  stats.update(0, true);
  stats.update(1000, true);
  stats.update(2000, true);
  HYDRO_CHECK_EQ(stats.connectCount(), 1);
  HYDRO_CHECK_EQ(stats.disconnectCount(), 0);
}

}  // namespace