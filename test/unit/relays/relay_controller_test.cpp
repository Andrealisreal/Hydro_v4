#include "hydro/relays/relay_controller.hpp"

#include "fake_relay_bus.hpp"
#include "test_framework.h"

namespace {

using hydro::relays::kCompressorChannel;
using hydro::relays::kFailureLight;
using hydro::relays::kFailurePump;
using hydro::relays::kFansChannel;
using hydro::relays::kHeaterChannel;
using hydro::relays::kLightChannelA;
using hydro::relays::kLightChannelB;
using hydro::relays::kMaxPwmLevel;
using hydro::relays::kPumpChannel;
using hydro::relays::LoadDemand;
using hydro::relays::LoadState;
using hydro::relays::RelayController;
using hydro::relays::RelayModule;
using hydro::relays::safeDemand;
using hydro::test::FakeRelayBus;

/// @brief Набор, в котором все нагрузки включены.
LoadDemand allOn() {
  LoadDemand demand;
  demand.light = LoadState::kOn;
  demand.heater = LoadState::kOn;
  demand.compressor = LoadState::kOn;
  demand.fans = LoadState::kOn;
  demand.pump_pwm = 2048;
  return demand;
}

/// @brief Уровень канала света.
bool lightLevel(FakeRelayBus& bus, uint8_t channel) {
  return bus.level(RelayModule::kLight, channel);
}

/// @brief Уровень канала нагревателя или компрессора.
bool heaterLevel(FakeRelayBus& bus, uint8_t channel) {
  return bus.level(RelayModule::kHeaterCompressor, channel);
}

/// @brief Уровень канала вентиляторов.
bool fansLevel(FakeRelayBus& bus) {
  return bus.level(RelayModule::kFanPump, kFansChannel);
}

/// @brief Уровень ШИМ насоса.
uint16_t pumpLevel(FakeRelayBus& bus) {
  return bus.pwmLevel(RelayModule::kFanPump, kPumpChannel);
}

/// @brief Старт переводит нагрузки в безопасное состояние.
HYDRO_TEST(RelayControllerBeginTests, begin_appliesSafeState) {
  FakeRelayBus bus;
  RelayController controller(bus);
  HYDRO_CHECK(controller.begin(1000));

  HYDRO_CHECK_EQ(pumpLevel(bus), 0);
  HYDRO_CHECK(heaterLevel(bus, kHeaterChannel) == false);
  HYDRO_CHECK(fansLevel(bus) == false);
  HYDRO_CHECK(lightLevel(bus, kLightChannelA) == false);
  HYDRO_CHECK(lightLevel(bus, kLightChannelB) == false);
  // Компрессор на НЗ-контакте: «включён» означает обесточенное реле.
  HYDRO_CHECK(heaterLevel(bus, kCompressorChannel) == false);
}

/// @brief Частота ШИМ задаётся при старте и приводится к диапазону модуля.
HYDRO_TEST(RelayControllerBeginTests, begin_setsClampedFrequency) {
  FakeRelayBus bus;
  RelayController controller(bus);
  HYDRO_CHECK(controller.begin(12000));
  HYDRO_CHECK_EQ(bus.freq, 11999);
  HYDRO_CHECK_EQ(controller.pwmFrequency(), 11999);
  HYDRO_CHECK_EQ(bus.freq_calls, 1);
}

/// @brief Отсутствие модуля 0x10 делает старт неуспешным.
HYDRO_TEST(RelayControllerBeginTests, begin_missingFanPumpModule_fails) {
  FakeRelayBus bus;
  bus.present[2] = false;
  RelayController controller(bus);
  HYDRO_CHECK(!controller.begin(1000));
  HYDRO_CHECK(!controller.isModuleAvailable(RelayModule::kFanPump));
  HYDRO_CHECK(controller.isModuleAvailable(RelayModule::kLight));
}

/// @brief Включение света переключает оба канала одновременно.
HYDRO_TEST(RelayControllerApplyTests, lightOn_drivesBothChannels) {
  FakeRelayBus bus;
  RelayController controller(bus);
  HYDRO_CHECK(controller.begin(1000));

  LoadDemand demand = safeDemand();
  demand.light = LoadState::kOn;
  HYDRO_CHECK(controller.apply(demand));

  HYDRO_CHECK(lightLevel(bus, kLightChannelA) == true);
  HYDRO_CHECK(lightLevel(bus, kLightChannelB) == true);
  HYDRO_CHECK(controller.applied().light == LoadState::kOn);
}

/// @brief Выключение компрессора поднимает уровень на НЗ-канале.
HYDRO_TEST(RelayControllerApplyTests, compressorOff_drivesChannelHigh) {
  FakeRelayBus bus;
  RelayController controller(bus);
  HYDRO_CHECK(controller.begin(1000));
  HYDRO_CHECK(heaterLevel(bus, kCompressorChannel) == false);

  LoadDemand demand = safeDemand();
  demand.compressor = LoadState::kOff;
  HYDRO_CHECK(controller.apply(demand));
  HYDRO_CHECK(heaterLevel(bus, kCompressorChannel) == true);
}

/// @brief Уровень ШИМ насоса передаётся модулю 0x10.
HYDRO_TEST(RelayControllerApplyTests, pumpPwm_passedToModule) {
  FakeRelayBus bus;
  RelayController controller(bus);
  HYDRO_CHECK(controller.begin(1000));

  LoadDemand demand = safeDemand();
  demand.pump_pwm = 2048;
  HYDRO_CHECK(controller.apply(demand));
  HYDRO_CHECK_EQ(pumpLevel(bus), 2048);
  HYDRO_CHECK_EQ(controller.applied().pump_pwm, 2048);
}

/// @brief Повторное применение того же набора не занимает шину.
HYDRO_TEST(RelayControllerApplyTests, sameDemand_doesNotRewrite) {
  FakeRelayBus bus;
  RelayController controller(bus);
  HYDRO_CHECK(controller.begin(1000));

  const LoadDemand demand = allOn();
  HYDRO_CHECK(controller.apply(demand));
  const uint16_t writes_after_first = bus.digital_writes;

  HYDRO_CHECK(controller.apply(demand));
  HYDRO_CHECK_EQ(bus.digital_writes, writes_after_first);
}

/// @brief Несогласованный набор отвергается без записи в шину.
HYDRO_TEST(RelayControllerApplyTests, inconsistentDemand_rejected) {
  FakeRelayBus bus;
  RelayController controller(bus);
  HYDRO_CHECK(controller.begin(1000));
  const uint16_t writes_before = bus.digital_writes;

  LoadDemand demand = safeDemand();
  demand.pump_pwm = static_cast<uint16_t>(kMaxPwmLevel + 1);
  HYDRO_CHECK(!controller.apply(demand));
  HYDRO_CHECK_EQ(bus.digital_writes, writes_before);
  HYDRO_CHECK_EQ(controller.applied().pump_pwm, 0);
}

/// @brief Отказ записи не меняет применённое состояние.
HYDRO_TEST(RelayControllerApplyTests, writeFailure_keepsAppliedState) {
  FakeRelayBus bus;
  RelayController controller(bus);
  HYDRO_CHECK(controller.begin(1000));

  bus.write_fail = true;
  LoadDemand demand = safeDemand();
  demand.light = LoadState::kOn;
  demand.pump_pwm = 1;
  HYDRO_CHECK(!controller.apply(demand));
  HYDRO_CHECK(controller.applied().light == LoadState::kOff);
  HYDRO_CHECK((controller.lastFailureMask() & kFailureLight) != 0);
  HYDRO_CHECK((controller.lastFailureMask() & kFailurePump) != 0);
}

/// @brief Успешная запись очищает маску предыдущего отказа.
HYDRO_TEST(RelayControllerApplyTests, successfulWrite_clearsFailureMask) {
  FakeRelayBus bus;
  RelayController controller(bus);
  HYDRO_CHECK(controller.begin(1000));

  bus.write_fail = true;
  HYDRO_CHECK(!controller.apply(allOn()));
  bus.write_fail = false;
  HYDRO_CHECK(controller.apply(allOn()));
  HYDRO_CHECK_EQ(controller.lastFailureMask(), 0);
}

/// @brief Безопасное состояние возвращает нагрузки в исходное положение.
HYDRO_TEST(RelayControllerApplyTests, applySafe_restoresDefaults) {
  FakeRelayBus bus;
  RelayController controller(bus);
  HYDRO_CHECK(controller.begin(1000));
  HYDRO_CHECK(controller.apply(allOn()));

  HYDRO_CHECK(controller.applySafe());
  HYDRO_CHECK_EQ(pumpLevel(bus), 0);
  HYDRO_CHECK(lightLevel(bus, kLightChannelA) == false);
  HYDRO_CHECK(heaterLevel(bus, kHeaterChannel) == false);
  HYDRO_CHECK(fansLevel(bus) == false);
  HYDRO_CHECK(heaterLevel(bus, kCompressorChannel) == false);
}

/// @brief После старта фактическое состояние совпадает с записанным.
HYDRO_TEST(RelayControllerVerifyTests, afterBegin_noMismatch) {
  FakeRelayBus bus;
  RelayController controller(bus);
  HYDRO_CHECK(controller.begin(1000));
  HYDRO_CHECK_EQ(controller.verify(), 0);
}

/// @brief Внешнее изменение уровня обнаруживается проверкой.
HYDRO_TEST(RelayControllerVerifyTests, changedLevel_detected) {
  FakeRelayBus bus;
  RelayController controller(bus);
  HYDRO_CHECK(controller.begin(1000));

  bus.level(RelayModule::kHeaterCompressor, kHeaterChannel) = true;
  HYDRO_CHECK_EQ(controller.verify(), 1);
}

/// @brief Отказ чтения считается расхождением.
HYDRO_TEST(RelayControllerVerifyTests, readFailure_counted) {
  FakeRelayBus bus;
  RelayController controller(bus);
  HYDRO_CHECK(controller.begin(1000));

  bus.read_fail = true;
  HYDRO_CHECK(controller.verify() > 0);
}

/// @brief Расхождение по уровню ШИМ насоса обнаруживается.
HYDRO_TEST(RelayControllerVerifyTests, pumpPwmMismatch_detected) {
  FakeRelayBus bus;
  RelayController controller(bus);
  HYDRO_CHECK(controller.begin(1000));

  bus.pwmLevel(RelayModule::kFanPump, kPumpChannel) = 100;
  HYDRO_CHECK_EQ(controller.verify(), 1);
}

}  // namespace
