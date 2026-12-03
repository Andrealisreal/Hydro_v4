#include "hydro/web/water_quality_form.hpp"

#include <string>

#include "test_framework.h"

namespace {

using hydro::sensors::WaterQualityChannel;
using hydro::web::parseWaterQualityCalibrationForm;
using hydro::web::WaterQualityCalibrationCommand;

HYDRO_TEST(WaterQualityForm, ParsePh_acceptsThreeDecimalValue) {
  const std::string body = "channel=ph\nstage=1\nvalue=4.125\n";
  WaterQualityCalibrationCommand command{};
  HYDRO_CHECK(parseWaterQualityCalibrationForm(body.c_str(), body.size(), command));
  HYDRO_CHECK_EQ(static_cast<int>(command.channel), static_cast<int>(WaterQualityChannel::kPh));
  HYDRO_CHECK_EQ(command.stage, 1);
  HYDRO_CHECK_EQ(command.value, 4125);
}

HYDRO_TEST(WaterQualityForm, ParseTds_acceptsSecondStage) {
  const std::string body = "channel=tds&stage=2&value=1500";
  WaterQualityCalibrationCommand command{};
  HYDRO_CHECK(parseWaterQualityCalibrationForm(body.c_str(), body.size(), command));
  HYDRO_CHECK_EQ(static_cast<int>(command.channel), static_cast<int>(WaterQualityChannel::kTds));
  HYDRO_CHECK_EQ(command.stage, 2);
  HYDRO_CHECK_EQ(command.value, 1500);
}

HYDRO_TEST(WaterQualityForm, Parse_rejectsMissingField) {
  const std::string body = "channel=ph\nstage=1\n";
  WaterQualityCalibrationCommand command{};
  HYDRO_CHECK(!parseWaterQualityCalibrationForm(body.c_str(), body.size(), command));
}

HYDRO_TEST(WaterQualityForm, Parse_rejectsOutOfRangeValue) {
  const std::string body = "channel=ph&stage=1&value=14.001";
  WaterQualityCalibrationCommand command{};
  HYDRO_CHECK(!parseWaterQualityCalibrationForm(body.c_str(), body.size(), command));
}

}  // namespace