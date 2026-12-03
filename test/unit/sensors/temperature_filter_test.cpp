#include "hydro/sensors/temperature.hpp"
#include "test_framework.h"

namespace {

using hydro::sensors::TemperatureFilter;

/// @brief Пустое окно не даёт данных.
HYDRO_TEST(TemperatureFilterTests, empty_hasNoData) {
  const TemperatureFilter filter;
  HYDRO_CHECK(!filter.hasData());
  HYDRO_CHECK_EQ(filter.count(), 0);
  HYDRO_CHECK_EQ(filter.average(), 0);
}

/// @brief Одно измерение возвращается как есть.
HYDRO_TEST(TemperatureFilterTests, singleSample_returnsValue) {
  TemperatureFilter filter;
  filter.add(213);
  HYDRO_CHECK(filter.hasData());
  HYDRO_CHECK_EQ(filter.count(), 1);
  HYDRO_CHECK_EQ(filter.average(), 213);
}

/// @brief Среднее по двум измерениям считается с округлением.
HYDRO_TEST(TemperatureFilterTests, twoSamples_averagedWithRounding) {
  TemperatureFilter filter;
  filter.add(220);
  filter.add(225);
  HYDRO_CHECK_EQ(filter.count(), 2);
  HYDRO_CHECK_EQ(filter.average(), 223);  // 222.5 → 223
}

/// @brief Окно не растёт сверх глубины: старые значения вытесняются.
HYDRO_TEST(TemperatureFilterTests, windowDropsOldestSamples) {
  TemperatureFilter filter;
  filter.add(100);
  filter.add(100);
  filter.add(100);
  filter.add(100);
  filter.add(200);  // вытесняет одно значение 100
  HYDRO_CHECK_EQ(filter.count(), TemperatureFilter::kWindowSize);
  HYDRO_CHECK_EQ(filter.average(), 125);  // (100*3 + 200) / 4
}

/// @brief Отрицательные значения усредняются корректно.
HYDRO_TEST(TemperatureFilterTests, negativeValues_averaged) {
  TemperatureFilter filter;
  filter.add(-50);
  filter.add(-70);
  HYDRO_CHECK_EQ(filter.average(), -60);
}

/// @brief Сброс очищает окно.
HYDRO_TEST(TemperatureFilterTests, reset_clearsWindow) {
  TemperatureFilter filter;
  filter.add(200);
  filter.add(210);
  filter.reset();
  HYDRO_CHECK(!filter.hasData());
  HYDRO_CHECK_EQ(filter.average(), 0);
}

/// @brief После сброса окно снова наполняется с нуля.
HYDRO_TEST(TemperatureFilterTests, addAfterReset_startsFresh) {
  TemperatureFilter filter;
  filter.add(200);
  filter.reset();
  filter.add(300);
  HYDRO_CHECK_EQ(filter.count(), 1);
  HYDRO_CHECK_EQ(filter.average(), 300);
}

}  // namespace