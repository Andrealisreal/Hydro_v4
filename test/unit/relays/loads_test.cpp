#include "hydro/relays/loads.hpp"

#include "test_framework.h"

namespace {

using hydro::relays::channelLevelIsHigh;
using hydro::relays::clampPwmFrequency;
using hydro::relays::ContactType;
using hydro::relays::isConsistent;
using hydro::relays::kMaxPwmFreqHz;
using hydro::relays::kMaxPwmLevel;
using hydro::relays::kMinPwmFreqHz;
using hydro::relays::LoadDemand;
using hydro::relays::LoadState;
using hydro::relays::moduleAddress;
using hydro::relays::moduleIndex;
using hydro::relays::RelayModule;
using hydro::relays::safeDemand;

/// @brief Безопасное состояние: насос и нагреватель выключены, компрессор работает.
HYDRO_TEST(RelaysSafeDemandTests, safeDemand_keepsOnlyCompressorOn) {
  const LoadDemand demand = safeDemand();
  HYDRO_CHECK(demand.light == LoadState::kOff);
  HYDRO_CHECK(demand.heater == LoadState::kOff);
  HYDRO_CHECK(demand.compressor == LoadState::kOn);
  HYDRO_CHECK(demand.fans == LoadState::kOff);
  HYDRO_CHECK_EQ(demand.pump_pwm, 0);
}

/// @brief Безопасное состояние проходит проверку согласованности.
HYDRO_TEST(RelaysSafeDemandTests, safeDemand_isConsistent) {
  HYDRO_CHECK(isConsistent(safeDemand()));
}

/// @brief Максимальный уровень ШИМ допустим, на единицу больше — нет.
HYDRO_TEST(RelaysConsistencyTests, pumpLevel_boundary) {
  LoadDemand demand = safeDemand();
  demand.pump_pwm = kMaxPwmLevel;
  HYDRO_CHECK(isConsistent(demand));

  demand.pump_pwm = static_cast<uint16_t>(kMaxPwmLevel + 1);
  HYDRO_CHECK(!isConsistent(demand));
}

/// @brief Нормально-замкнутый контакт инвертирует уровень.
HYDRO_TEST(RelaysContactTests, normallyClosed_invertsLevel) {
  HYDRO_CHECK(channelLevelIsHigh(LoadState::kOn, ContactType::kNormallyClosed) == false);
  HYDRO_CHECK(channelLevelIsHigh(LoadState::kOff, ContactType::kNormallyClosed) == true);
}

/// @brief Нормально-разомкнутый контакт передаёт состояние без инверсии.
HYDRO_TEST(RelaysContactTests, normallyOpen_keepsLevel) {
  HYDRO_CHECK(channelLevelIsHigh(LoadState::kOn, ContactType::kNormallyOpen) == true);
  HYDRO_CHECK(channelLevelIsHigh(LoadState::kOff, ContactType::kNormallyOpen) == false);
}

/// @brief Частота приводится к диапазону, который принимает библиотека модуля.
HYDRO_TEST(RelaysFrequencyTests, clamp_coversBoundaries) {
  HYDRO_CHECK_EQ(clampPwmFrequency(0), kMinPwmFreqHz);
  HYDRO_CHECK_EQ(clampPwmFrequency(1), 1);
  HYDRO_CHECK_EQ(clampPwmFrequency(5000), 5000);
  HYDRO_CHECK_EQ(clampPwmFrequency(kMaxPwmFreqHz), kMaxPwmFreqHz);
  HYDRO_CHECK_EQ(clampPwmFrequency(12000), kMaxPwmFreqHz);
  HYDRO_CHECK_EQ(clampPwmFrequency(20000), kMaxPwmFreqHz);
}

/// @brief Ровно 12000 Гц — значение, которое библиотека игнорирует.
HYDRO_TEST(RelaysFrequencyTests, requestedTwelveThousand_isReduced) {
  HYDRO_CHECK_EQ(clampPwmFrequency(12000), 11999);
  HYDRO_CHECK(kMaxPwmFreqHz < 12000);
}

/// @brief Индексы и адреса модулей соответствуют AGENTS.md §9.2.
HYDRO_TEST(RelaysModuleTests, indexAndAddress_matchTable) {
  HYDRO_CHECK_EQ(moduleIndex(RelayModule::kLight), 0);
  HYDRO_CHECK_EQ(moduleIndex(RelayModule::kHeaterCompressor), 1);
  HYDRO_CHECK_EQ(moduleIndex(RelayModule::kFanPump), 2);

  HYDRO_CHECK_EQ(moduleAddress(RelayModule::kLight), 0x08);
  HYDRO_CHECK_EQ(moduleAddress(RelayModule::kHeaterCompressor), 0x09);
  HYDRO_CHECK_EQ(moduleAddress(RelayModule::kFanPump), 0x10);
}

}  // namespace