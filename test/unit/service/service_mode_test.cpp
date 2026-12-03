#include "hydro/service/service_mode.hpp"

#include "test_framework.h"

namespace {

using hydro::relays::LoadState;
using hydro::safety::SafetyVerdict;
using hydro::service::checkChannel;
using hydro::service::checkManualWatering;
using hydro::service::DenyReason;
using hydro::service::kServiceTimeoutMs;
using hydro::service::ServiceChannel;
using hydro::service::ServiceMode;

/// @brief Решение защиты «всё в порядке».
SafetyVerdict healthy() {
  SafetyVerdict verdict{};
  verdict.pump_allowed = true;
  verdict.heater_allowed = true;
  verdict.watering_allowed = true;
  return verdict;
}

SafetyVerdict latched() {
  SafetyVerdict verdict = healthy();
  verdict.low_level_latched = true;
  verdict.pump_allowed = false;
  verdict.heater_allowed = false;
  verdict.watering_allowed = false;
  return verdict;
}

SafetyVerdict i2cLost() {
  SafetyVerdict verdict = healthy();
  verdict.loads_safe_required = true;
  return verdict;
}

}  // namespace

HYDRO_TEST(ServicePermission, HealthyState_allChannelsAllowed) {
  for (uint8_t index = 0; index < hydro::service::kServiceChannelCount; ++index) {
    const auto channel = static_cast<ServiceChannel>(index);
    const auto permission = checkChannel(channel, healthy(), true, 4095);
    HYDRO_CHECK(permission.allowed);
    HYDRO_CHECK_EQ(static_cast<int>(permission.reason), static_cast<int>(DenyReason::kNone));
  }
}

HYDRO_TEST(ServicePermission, Latched_pumpAndHeaterDenied) {
  HYDRO_CHECK(!checkChannel(ServiceChannel::kPump, latched(), true, 4095).allowed);
  HYDRO_CHECK_EQ(
      static_cast<int>(checkChannel(ServiceChannel::kPump, latched(), true, 4095).reason),
      static_cast<int>(DenyReason::kLowLevelLatched));
  HYDRO_CHECK(!checkChannel(ServiceChannel::kHeater, latched(), true, 4095).allowed);
}

HYDRO_TEST(ServicePermission, Latched_fansLightCompressorStillAllowed) {
  // Защёлка запрещает только насос и нагреватель (AGENTS.md §9.3.1).
  HYDRO_CHECK(checkChannel(ServiceChannel::kFans, latched(), true, 4095).allowed);
  HYDRO_CHECK(checkChannel(ServiceChannel::kLight, latched(), true, 4095).allowed);
  HYDRO_CHECK(checkChannel(ServiceChannel::kCompressor, latched(), true, 4095).allowed);
}

HYDRO_TEST(ServicePermission, CriticalI2c_deniesEveryChannel) {
  for (uint8_t index = 0; index < hydro::service::kServiceChannelCount; ++index) {
    const auto channel = static_cast<ServiceChannel>(index);
    const auto permission = checkChannel(channel, i2cLost(), true, 4095);
    HYDRO_CHECK(!permission.allowed);
    HYDRO_CHECK_EQ(static_cast<int>(permission.reason), static_cast<int>(DenyReason::kCriticalI2c));
  }
}

HYDRO_TEST(ServicePermission, HeaterWithoutTemperature_denied) {
  const auto permission = checkChannel(ServiceChannel::kHeater, healthy(), false, 4095);
  HYDRO_CHECK(!permission.allowed);
  HYDRO_CHECK_EQ(static_cast<int>(permission.reason),
                 static_cast<int>(DenyReason::kTemperatureInvalid));
}

HYDRO_TEST(ServicePermission, HeaterWithInvalidVerdict_denied) {
  SafetyVerdict verdict = healthy();
  verdict.heater_allowed = false;
  HYDRO_CHECK(!checkChannel(ServiceChannel::kHeater, verdict, true, 4095).allowed);
}

HYDRO_TEST(ServicePermission, ManualWatering_requiresAllAutomationConditions) {
  HYDRO_CHECK(checkManualWatering(healthy(), true, false, false, false, 4095, 20).allowed);
  HYDRO_CHECK_EQ(
      static_cast<int>(checkManualWatering(healthy(), false, false, false, false, 4095, 20).reason),
      static_cast<int>(DenyReason::kWateringWindowClosed));
  HYDRO_CHECK_EQ(
      static_cast<int>(checkManualWatering(healthy(), true, false, false, false, 0, 20).reason),
      static_cast<int>(DenyReason::kPumpDisabled));
  HYDRO_CHECK_EQ(
      static_cast<int>(checkManualWatering(healthy(), true, false, false, false, 4095, 0).reason),
      static_cast<int>(DenyReason::kStageRunDisabled));
  HYDRO_CHECK_EQ(
      static_cast<int>(checkManualWatering(healthy(), true, true, false, false, 4095, 20).reason),
      static_cast<int>(DenyReason::kAutomationHold));
  HYDRO_CHECK_EQ(
      static_cast<int>(checkManualWatering(healthy(), true, false, true, false, 4095, 20).reason),
      static_cast<int>(DenyReason::kServiceActive));
}

HYDRO_TEST(ServicePermission, PumpWithZeroPwm_denied) {
  const auto permission = checkChannel(ServiceChannel::kPump, healthy(), true, 0);
  HYDRO_CHECK(!permission.allowed);
  HYDRO_CHECK_EQ(static_cast<int>(permission.reason), static_cast<int>(DenyReason::kPumpDisabled));
}

HYDRO_TEST(ServicePermission, ChannelNames_areStableTokens) {
  HYDRO_CHECK_STREQ(hydro::service::channelName(ServiceChannel::kFans), "fans");
  HYDRO_CHECK_STREQ(hydro::service::channelName(ServiceChannel::kPump), "pump");
  HYDRO_CHECK_STREQ(hydro::service::channelName(ServiceChannel::kCompressor), "compressor");
}

HYDRO_TEST(ServicePermission, DenyReasonText_isRussian) {
  HYDRO_CHECK_STREQ(hydro::service::denyReasonText(DenyReason::kNone), "");
  HYDRO_CHECK(hydro::service::denyReasonText(DenyReason::kLowLevelLatched)[0] != '\0');
}
HYDRO_TEST(ServiceMode, NewSession_isInactive) {
  ServiceMode service;
  HYDRO_CHECK(!service.active());
  HYDRO_CHECK_EQ(service.remainingMs(0), 0);
  HYDRO_CHECK(!service.isOn(ServiceChannel::kPump));
}

HYDRO_TEST(ServiceMode, Begin_startsSessionWithFullTime) {
  ServiceMode service;
  service.begin(1000);
  HYDRO_CHECK(service.active());
  HYDRO_CHECK_EQ(service.remainingMs(1000), kServiceTimeoutMs);
  HYDRO_CHECK_EQ(service.remainingMs(1000 + kServiceTimeoutMs / 2), kServiceTimeoutMs / 2);
}

HYDRO_TEST(ServiceMode, Update_beforeDeadline_keepsSession) {
  ServiceMode service;
  service.begin(0);
  service.update(kServiceTimeoutMs - 1);
  HYDRO_CHECK(service.active());
  HYDRO_CHECK(!service.justExpired());
}

HYDRO_TEST(ServiceMode, Update_afterDeadline_expiresAndClearsChannels) {
  ServiceMode service;
  service.begin(0);
  service.setChannel(ServiceChannel::kPump, true);
  service.update(kServiceTimeoutMs + 1);
  HYDRO_CHECK(!service.active());
  HYDRO_CHECK(service.justExpired());
  HYDRO_CHECK(!service.isOn(ServiceChannel::kPump));
}

HYDRO_TEST(ServiceMode, Update_whenInactive_neverExpires) {
  ServiceMode service;
  service.update(100000);
  HYDRO_CHECK(!service.justExpired());
}

HYDRO_TEST(ServiceMode, Begin_extendsRunningSession) {
  ServiceMode service;
  service.begin(0);
  service.begin(kServiceTimeoutMs / 2);
  HYDRO_CHECK_EQ(service.remainingMs(kServiceTimeoutMs / 2), kServiceTimeoutMs);
}

HYDRO_TEST(ServiceMode, Exit_clearsChannelsAndSession) {
  ServiceMode service;
  service.begin(0);
  service.setChannel(ServiceChannel::kLight, true);
  service.exit();
  HYDRO_CHECK(!service.active());
  HYDRO_CHECK(!service.isOn(ServiceChannel::kLight));
}

HYDRO_TEST(ServiceMode, AllOff_keepsSessionActive) {
  ServiceMode service;
  service.begin(0);
  service.setChannel(ServiceChannel::kPump, true);
  service.setChannel(ServiceChannel::kLight, true);
  service.allOff();
  HYDRO_CHECK(service.active());
  HYDRO_CHECK(!service.isOn(ServiceChannel::kPump));
  HYDRO_CHECK(!service.isOn(ServiceChannel::kLight));
}

HYDRO_TEST(ServiceMode, SetChannel_outOfRange_isIgnored) {
  ServiceMode service;
  service.begin(0);
  service.setChannel(ServiceChannel::kCount, true);
  HYDRO_CHECK(!service.isOn(ServiceChannel::kCount));
}

HYDRO_TEST(ServiceMode, Demand_followsChannelsAndPumpLevel) {
  ServiceMode service;
  service.begin(0);
  service.setChannel(ServiceChannel::kPump, true);
  service.setChannel(ServiceChannel::kHeater, true);

  const auto demand = service.demand(3000);
  HYDRO_CHECK_EQ(demand.pump_pwm, 3000);
  HYDRO_CHECK_EQ(static_cast<int>(demand.heater), static_cast<int>(LoadState::kOn));
  HYDRO_CHECK_EQ(static_cast<int>(demand.light), static_cast<int>(LoadState::kOff));
  HYDRO_CHECK_EQ(static_cast<int>(demand.fans), static_cast<int>(LoadState::kOff));
  HYDRO_CHECK_EQ(static_cast<int>(demand.compressor), static_cast<int>(LoadState::kOff));
}

HYDRO_TEST(ServiceMode, Demand_pumpOffHasZeroPwm) {
  ServiceMode service;
  service.begin(0);
  HYDRO_CHECK_EQ(service.demand(4095).pump_pwm, 0);
}

HYDRO_TEST(ServiceMode, Demand_canRequestAllChannels) {
  ServiceMode service;
  service.begin(0);
  for (uint8_t index = 0; index < hydro::service::kServiceChannelCount; ++index) {
    service.setChannel(static_cast<ServiceChannel>(index), true);
  }
  const auto demand = service.demand(4095);
  HYDRO_CHECK_EQ(demand.pump_pwm, 4095);
  HYDRO_CHECK_EQ(static_cast<int>(demand.light), static_cast<int>(LoadState::kOn));
  HYDRO_CHECK_EQ(static_cast<int>(demand.fans), static_cast<int>(LoadState::kOn));
  HYDRO_CHECK_EQ(static_cast<int>(demand.heater), static_cast<int>(LoadState::kOn));
  HYDRO_CHECK_EQ(static_cast<int>(demand.compressor), static_cast<int>(LoadState::kOn));
}