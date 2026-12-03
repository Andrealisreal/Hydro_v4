#include "hydro/web/service_form.hpp"

#include <cstring>

#include "test_framework.h"

namespace {

using hydro::service::ServiceChannel;
using hydro::web::parseServiceCommand;
using hydro::web::ServiceAction;

bool parse(const char* text, ServiceAction& action, ServiceChannel& channel, bool& on) {
  return parseServiceCommand(text, std::strlen(text), action, channel, on);
}

HYDRO_TEST(ServiceForm, Parse_reboot_isRecognised) {
  ServiceAction action = ServiceAction::kExit;
  ServiceChannel channel = ServiceChannel::kFans;
  bool on = true;
  HYDRO_CHECK(parse("command=reboot", action, channel, on));
  HYDRO_CHECK_EQ(static_cast<int>(action), static_cast<int>(ServiceAction::kReboot));
}

}  // namespace

HYDRO_TEST(ServiceForm, Parse_manualWatering_isRecognised) {
  ServiceAction action = ServiceAction::kAllOff;
  ServiceChannel channel = ServiceChannel::kFans;
  bool on = false;
  HYDRO_CHECK(parse("command=manual_watering", action, channel, on));
  HYDRO_CHECK_EQ(static_cast<int>(action), static_cast<int>(ServiceAction::kManualWatering));
  HYDRO_CHECK_EQ(static_cast<int>(channel), static_cast<int>(ServiceChannel::kPump));
  HYDRO_CHECK(on);
}

HYDRO_TEST(ServiceForm, Parse_pumpOn_isChannelCommand) {
  ServiceAction action = ServiceAction::kAllOff;
  ServiceChannel channel = ServiceChannel::kFans;
  bool on = false;
  HYDRO_CHECK(parse("command=pump_on", action, channel, on));
  HYDRO_CHECK_EQ(static_cast<int>(action), static_cast<int>(ServiceAction::kSetChannel));
  HYDRO_CHECK_EQ(static_cast<int>(channel), static_cast<int>(ServiceChannel::kPump));
  HYDRO_CHECK(on);
}

HYDRO_TEST(ServiceForm, Parse_channelOn_setsActionAndChannel) {
  ServiceAction action = ServiceAction::kAllOff;
  ServiceChannel channel = ServiceChannel::kFans;
  bool on = false;
  HYDRO_CHECK(parse("command=fans_on", action, channel, on));
  HYDRO_CHECK_EQ(static_cast<int>(action), static_cast<int>(ServiceAction::kSetChannel));
  HYDRO_CHECK_EQ(static_cast<int>(channel), static_cast<int>(ServiceChannel::kFans));
  HYDRO_CHECK(on);
}

HYDRO_TEST(ServiceForm, Parse_channelOff_setsOnFalse) {
  ServiceAction action = ServiceAction::kAllOff;
  ServiceChannel channel = ServiceChannel::kFans;
  bool on = true;
  HYDRO_CHECK(parse("command=heater_off", action, channel, on));
  HYDRO_CHECK_EQ(static_cast<int>(channel), static_cast<int>(ServiceChannel::kHeater));
  HYDRO_CHECK(!on);
}

HYDRO_TEST(ServiceForm, Parse_allChannels_areRecognised) {
  struct Case {
    const char* token;
    ServiceChannel channel;
  };
  const Case kCases[] = {
      {"fans_on", ServiceChannel::kFans},
      {"light_on", ServiceChannel::kLight},
      {"heater_on", ServiceChannel::kHeater},
      {"compressor_on", ServiceChannel::kCompressor},
  };
  for (uint8_t index = 0; index < sizeof(kCases) / sizeof(kCases[0]); ++index) {
    ServiceAction action = ServiceAction::kExit;
    ServiceChannel channel = ServiceChannel::kCount;
    bool on = false;
    HYDRO_CHECK(parse(kCases[index].token, action, channel, on));
    HYDRO_CHECK_EQ(static_cast<int>(channel), static_cast<int>(kCases[index].channel));
    HYDRO_CHECK_EQ(static_cast<int>(action), static_cast<int>(ServiceAction::kSetChannel));
    HYDRO_CHECK(on);
  }
}

HYDRO_TEST(ServiceForm, Parse_allOff_andExit) {
  ServiceAction action = ServiceAction::kSetChannel;
  ServiceChannel channel = ServiceChannel::kFans;
  bool on = true;
  HYDRO_CHECK(parse("command=all_off", action, channel, on));
  HYDRO_CHECK_EQ(static_cast<int>(action), static_cast<int>(ServiceAction::kAllOff));

  HYDRO_CHECK(parse("command=exit", action, channel, on));
  HYDRO_CHECK_EQ(static_cast<int>(action), static_cast<int>(ServiceAction::kExit));
}

HYDRO_TEST(ServiceForm, Parse_bareToken_isAccepted) {
  // Удобно для ручных запросов: префикс `command=` не обязателен.
  ServiceAction action = ServiceAction::kAllOff;
  ServiceChannel channel = ServiceChannel::kFans;
  bool on = false;
  HYDRO_CHECK(parse("light_on", action, channel, on));
  HYDRO_CHECK_EQ(static_cast<int>(channel), static_cast<int>(ServiceChannel::kLight));
}

HYDRO_TEST(ServiceForm, Parse_trailingNewline_isIgnored) {
  ServiceAction action = ServiceAction::kAllOff;
  ServiceChannel channel = ServiceChannel::kFans;
  bool on = false;
  HYDRO_CHECK(parse("command=fans_on\r\n", action, channel, on));
  HYDRO_CHECK_EQ(static_cast<int>(channel), static_cast<int>(ServiceChannel::kFans));
}

HYDRO_TEST(ServiceForm, Parse_unknownToken_isRejected) {
  ServiceAction action = ServiceAction::kAllOff;
  ServiceChannel channel = ServiceChannel::kFans;
  bool on = false;
  HYDRO_CHECK(!parse("command=reactor_on", action, channel, on));
  HYDRO_CHECK(!parse("command=fans_maybe", action, channel, on));
  HYDRO_CHECK(!parse("command=fans", action, channel, on));
}

HYDRO_TEST(ServiceForm, Parse_emptyBody_isRejected) {
  ServiceAction action = ServiceAction::kAllOff;
  ServiceChannel channel = ServiceChannel::kFans;
  bool on = false;
  HYDRO_CHECK(!parseServiceCommand("", 0, action, channel, on));
  HYDRO_CHECK(!parseServiceCommand(nullptr, 4, action, channel, on));
}