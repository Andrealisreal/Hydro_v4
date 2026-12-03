#include "hydro/sensors/climate.hpp"

#include <cmath>

#include "test_framework.h"

namespace {

using hydro::sensors::ClimateLogic;
using hydro::sensors::ClimateSnapshot;
using hydro::sensors::ClimateStatus;
using hydro::sensors::convertReading;

HYDRO_TEST(Climate, convertReading_acceptsSensorLimits) {
  ClimateSnapshot out{};
  HYDRO_CHECK_EQ(static_cast<int>(convertReading(-40.0f, 0.0f, out)),
                 static_cast<int>(ClimateStatus::kOk));
  HYDRO_CHECK_EQ(out.temperature_c10, -400);
  HYDRO_CHECK_EQ(out.humidity_centi_percent, 0);
  HYDRO_CHECK_EQ(static_cast<int>(convertReading(85.0f, 100.0f, out)),
                 static_cast<int>(ClimateStatus::kOk));
  HYDRO_CHECK_EQ(out.temperature_c10, 850);
  HYDRO_CHECK_EQ(out.humidity_centi_percent, 10000);
}

HYDRO_TEST(Climate, convertReading_rejectsInvalidAndNaN) {
  ClimateSnapshot out{};
  HYDRO_CHECK_EQ(static_cast<int>(convertReading(-40.1f, 50.0f, out)),
                 static_cast<int>(ClimateStatus::kOutOfRange));
  HYDRO_CHECK_EQ(static_cast<int>(convertReading(20.0f, 100.1f, out)),
                 static_cast<int>(ClimateStatus::kOutOfRange));
  HYDRO_CHECK_EQ(static_cast<int>(convertReading(NAN, 50.0f, out)),
                 static_cast<int>(ClimateStatus::kOutOfRange));
}

HYDRO_TEST(Climate, convertReading_roundsNegativeTemperatureAndHumidity) {
  ClimateSnapshot out{};
  HYDRO_CHECK_EQ(static_cast<int>(convertReading(-0.05f, 12.345f, out)),
                 static_cast<int>(ClimateStatus::kOk));
  HYDRO_CHECK_EQ(out.temperature_c10, -1);
  HYDRO_CHECK_EQ(out.humidity_centi_percent, 1235);
}

HYDRO_TEST(Climate, logic_initialFailureDoesNotStartGraceWindow) {
  ClimateLogic logic;
  logic.update(ClimateStatus::kDisconnected, 0.0f, 0.0f, 1000);
  HYDRO_CHECK(!logic.snapshot().suspect);
  HYDRO_CHECK_EQ(logic.graceRemainingMs(1000), 0u);
  HYDRO_CHECK_EQ(logic.snapshot().status, ClimateStatus::kDisconnected);
}

HYDRO_TEST(Climate, logic_keepsLastValueDuringGrace) {
  ClimateLogic logic;
  logic.update(ClimateStatus::kOk, 23.45f, 56.78f, 100);
  logic.update(ClimateStatus::kDisconnected, 0.0f, 0.0f, 200);
  HYDRO_CHECK_EQ(logic.snapshot().status, ClimateStatus::kOk);
  HYDRO_CHECK_EQ(logic.snapshot().temperature_c10, 235);
  HYDRO_CHECK_EQ(logic.snapshot().humidity_centi_percent, 5678);
  HYDRO_CHECK(logic.snapshot().suspect);
  HYDRO_CHECK(logic.graceRemainingMs(200) > 0);
}

HYDRO_TEST(Climate, logic_clearsValueAfterGrace) {
  ClimateLogic logic;
  logic.update(ClimateStatus::kOk, 20.0f, 50.0f, 0);
  logic.update(ClimateStatus::kDisconnected, 0.0f, 0.0f, 100);
  logic.update(ClimateStatus::kDisconnected, 0.0f, 0.0f, 100 + ClimateLogic::kGraceMs);
  HYDRO_CHECK_EQ(logic.snapshot().status, ClimateStatus::kDisconnected);
  HYDRO_CHECK_EQ(logic.snapshot().temperature_c10, 0);
  HYDRO_CHECK_EQ(logic.snapshot().humidity_centi_percent, 0);
  HYDRO_CHECK(!logic.snapshot().suspect);
}

HYDRO_TEST(Climate, logic_validReadingResetsGrace) {
  ClimateLogic logic;
  logic.update(ClimateStatus::kOk, 20.0f, 50.0f, 0);
  logic.update(ClimateStatus::kDisconnected, 0.0f, 0.0f, 100);
  logic.update(ClimateStatus::kOk, 21.0f, 51.0f, 200);
  HYDRO_CHECK(!logic.snapshot().suspect);
  HYDRO_CHECK_EQ(logic.snapshot().temperature_c10, 210);
  HYDRO_CHECK_EQ(logic.snapshot().humidity_centi_percent, 5100);
  HYDRO_CHECK_EQ(logic.snapshot().failures, 1u);
  HYDRO_CHECK_EQ(logic.snapshot().updates, 2u);
}

}  // namespace