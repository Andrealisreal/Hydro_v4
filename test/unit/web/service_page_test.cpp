#include "hydro/web/service_page.hpp"

#include <cstdio>
#include <cstring>

#include "test_framework.h"

namespace {

using hydro::service::DenyReason;
using hydro::service::ServiceChannel;
using hydro::web::formatServicePage;
using hydro::web::kServicePageCapacity;
using hydro::web::StatusSnapshot;

bool contains(const char* text, const char* fragment) {
  return std::strstr(text, fragment) != nullptr;
}

size_t countOccurrences(const char* text, const char* fragment) {
  size_t count = 0;
  const size_t fragment_length = std::strlen(fragment);
  const char* current = text;
  while ((current = std::strstr(current, fragment)) != nullptr) {
    ++count;
    current += fragment_length;
  }
  return count;
}

StatusSnapshot makeSnapshot() {
  StatusSnapshot snapshot{};
  std::snprintf(snapshot.firmware, sizeof(snapshot.firmware), "0.1.0");
  std::snprintf(snapshot.web_version, sizeof(snapshot.web_version), "0.2.0");
  std::snprintf(snapshot.ip, sizeof(snapshot.ip), "192.168.31.180");
  snapshot.settings = hydro::settings::kDefaults;
  snapshot.pump_run_seconds = snapshot.settings.stages[0].run_seconds;
  snapshot.service.manual_watering_allowed = true;
  snapshot.service.manual_watering_reason = DenyReason::kNone;
  for (uint8_t index = 0; index < hydro::service::kServiceChannelCount; ++index) {
    snapshot.service.channel_allowed[index] = true;
    snapshot.service.channel_reason[index] = DenyReason::kNone;
  }
  return snapshot;
}

}  // namespace

HYDRO_TEST(ServicePage, Format_hasFormAndAllChannels) {
  char buffer[kServicePageCapacity] = {};
  size_t length = 0;
  HYDRO_CHECK(formatServicePage(makeSnapshot(), nullptr, true, buffer, sizeof(buffer), length));

  HYDRO_CHECK(contains(buffer, "<form method=\"post\" action=\"/api/service\""));
  HYDRO_CHECK(contains(buffer, "enctype=\"text/plain\""));
  HYDRO_CHECK(contains(buffer, "Вентиляторы"));
  HYDRO_CHECK(contains(buffer, "Насос"));
  HYDRO_CHECK(contains(buffer, "Освещение"));
  HYDRO_CHECK(contains(buffer, "Нагреватель"));
  HYDRO_CHECK(contains(buffer, "Компрессор"));
}

HYDRO_TEST(ServicePage, Format_eachChannelHasOnAndOffButtons) {
  char buffer[kServicePageCapacity] = {};
  size_t length = 0;
  HYDRO_CHECK(formatServicePage(makeSnapshot(), nullptr, true, buffer, sizeof(buffer), length));

  HYDRO_CHECK(contains(buffer, "value=\"fans_on\""));
  HYDRO_CHECK(contains(buffer, "value=\"fans_off\""));
  HYDRO_CHECK(contains(buffer, "value=\"pump_on\">Вкл"));
  HYDRO_CHECK(contains(buffer, "прошивка 0.1.0 · веб 0.2.0"));
  HYDRO_CHECK(contains(buffer, "value=\"pump_off\""));
  HYDRO_CHECK(contains(buffer, "value=\"compressor_on\""));
  HYDRO_CHECK(contains(buffer, "value=\"all_off\""));
  HYDRO_CHECK(contains(buffer, "value=\"exit\""));
}

HYDRO_TEST(ServicePage, Format_manualWatering_isSeparateFormAndButton) {
  char buffer[kServicePageCapacity] = {};
  size_t length = 0;
  HYDRO_CHECK(formatServicePage(makeSnapshot(), nullptr, true, buffer, sizeof(buffer), length));

  HYDRO_CHECK_EQ(countOccurrences(buffer, "value=\"manual_watering\""), 1);
  HYDRO_CHECK(
      contains(buffer,
               "<form method=\"post\" action=\"/api/service\" enctype=\"text/plain\">\n<div "
               "class=\"row\"><span class=\"name\">Разовый полив"));
  HYDRO_CHECK(contains(buffer, "value=\"pump_on\">Вкл"));
}

HYDRO_TEST(ServicePage, Format_manualWateringDenied_hasDisabledButtonAndReason) {
  StatusSnapshot snapshot = makeSnapshot();
  snapshot.service.manual_watering_allowed = false;
  snapshot.service.manual_watering_reason = DenyReason::kWateringWindowClosed;
  char buffer[kServicePageCapacity] = {};
  size_t length = 0;
  HYDRO_CHECK(formatServicePage(snapshot, nullptr, true, buffer, sizeof(buffer), length));
  HYDRO_CHECK(contains(buffer, "value=\"manual_watering\" disabled"));
  HYDRO_CHECK(contains(buffer, "окно полива закрыто"));
}

HYDRO_TEST(ServicePage, Format_deniedChannel_hasDisabledButtonAndReason) {
  StatusSnapshot snapshot = makeSnapshot();
  snapshot.service.channel_allowed[static_cast<uint8_t>(ServiceChannel::kPump)] = false;
  snapshot.service.channel_reason[static_cast<uint8_t>(ServiceChannel::kPump)] =
      DenyReason::kLowLevelLatched;
  snapshot.service.manual_watering_allowed = false;
  snapshot.service.manual_watering_reason = DenyReason::kLowLevelLatched;

  char buffer[kServicePageCapacity] = {};
  size_t length = 0;
  HYDRO_CHECK(formatServicePage(snapshot, nullptr, true, buffer, sizeof(buffer), length));

  // Кнопка разового запуска заблокирована, рядом — причина.
  HYDRO_CHECK(contains(buffer, "value=\"manual_watering\" disabled"));
  HYDRO_CHECK(contains(buffer, "заблокировано: авария низкого уровня"));
  // Выключение доступно всегда.
  HYDRO_CHECK(contains(buffer, "value=\"pump_off\">Выкл"));
}

HYDRO_TEST(ServicePage, Format_activeChannel_showsOnState) {
  StatusSnapshot snapshot = makeSnapshot();
  snapshot.service.channel_on[static_cast<uint8_t>(ServiceChannel::kLight)] = true;

  char buffer[kServicePageCapacity] = {};
  size_t length = 0;
  HYDRO_CHECK(formatServicePage(snapshot, nullptr, true, buffer, sizeof(buffer), length));
  HYDRO_CHECK(contains(buffer, "class=\"state ok\">включено"));
}

HYDRO_TEST(ServicePage, Format_channelTurnedOnButClamped_showsProtection) {
  StatusSnapshot snapshot = makeSnapshot();
  const uint8_t pump = static_cast<uint8_t>(ServiceChannel::kPump);
  snapshot.service.channel_on[pump] = true;
  snapshot.service.channel_allowed[pump] = false;
  snapshot.service.channel_reason[pump] = DenyReason::kLowLevelLatched;

  char buffer[kServicePageCapacity] = {};
  size_t length = 0;
  HYDRO_CHECK(formatServicePage(snapshot, nullptr, true, buffer, sizeof(buffer), length));
  HYDRO_CHECK(contains(buffer, "снято защитой"));
}

HYDRO_TEST(ServicePage, Format_activeSession_showsRemainingTime) {
  StatusSnapshot snapshot = makeSnapshot();
  snapshot.service.active = true;
  snapshot.service.remaining_ms = 552000;  // 9 мин 12 с

  char buffer[kServicePageCapacity] = {};
  size_t length = 0;
  HYDRO_CHECK(formatServicePage(snapshot, nullptr, true, buffer, sizeof(buffer), length));
  HYDRO_CHECK(contains(buffer, "активен"));
  HYDRO_CHECK(contains(buffer, "9 мин 12 с"));
}

HYDRO_TEST(ServicePage, Format_inactiveSession_saysAutomation) {
  char buffer[kServicePageCapacity] = {};
  size_t length = 0;
  HYDRO_CHECK(formatServicePage(makeSnapshot(), nullptr, true, buffer, sizeof(buffer), length));
  HYDRO_CHECK(contains(buffer, "не активен"));
  HYDRO_CHECK(contains(buffer, "автоматика"));
}
HYDRO_TEST(ServicePage, Format_rejectionNotice_isMarkedBad) {
  char buffer[kServicePageCapacity] = {};
  size_t length = 0;
  HYDRO_CHECK(formatServicePage(makeSnapshot(), "Насос: заблокировано.", false, buffer,
                                sizeof(buffer), length));
  HYDRO_CHECK(contains(buffer, "<div class=\"notice bad\">Насос: заблокировано.</div>"));
}

HYDRO_TEST(ServicePage, Format_alarmLatched_showsBanner) {
  StatusSnapshot snapshot = makeSnapshot();
  snapshot.alarm_low_level = true;

  char buffer[kServicePageCapacity] = {};
  size_t length = 0;
  HYDRO_CHECK(formatServicePage(snapshot, nullptr, true, buffer, sizeof(buffer), length));
  HYDRO_CHECK(contains(buffer, "АВАРИЯ: низкий уровень жидкости"));
}

HYDRO_TEST(ServicePage, Format_page_hasNoExternalResources) {
  char buffer[kServicePageCapacity] = {};
  size_t length = 0;
  HYDRO_CHECK(formatServicePage(makeSnapshot(), nullptr, true, buffer, sizeof(buffer), length));
  HYDRO_CHECK(!contains(buffer, "http://"));
  HYDRO_CHECK(!contains(buffer, "https://"));
  HYDRO_CHECK(contains(buffer, "<script>"));
  HYDRO_CHECK(contains(buffer, "POLL_MS=1000"));
}

HYDRO_TEST(ServicePage, Format_page_endsWithClosingHtml) {
  char buffer[kServicePageCapacity] = {};
  size_t length = 0;
  HYDRO_CHECK(formatServicePage(makeSnapshot(), nullptr, true, buffer, sizeof(buffer), length));
  HYDRO_CHECK_EQ(std::strncmp(buffer + length - 8, "</html>\n", 8), 0);
}

HYDRO_TEST(ServicePage, Format_worstCase_fitsDocumentedCapacity) {
  StatusSnapshot snapshot = makeSnapshot();
  snapshot.service.active = true;
  snapshot.service.remaining_ms = 0xFFFFFFFFu;
  snapshot.service.pending_commands = 255;
  snapshot.service.refused_total = 0xFFFFFFFFu;
  snapshot.alarm_low_level = true;
  snapshot.i2c_critical = true;
  snapshot.overflow = true;
  for (uint8_t index = 0; index < hydro::service::kServiceChannelCount; ++index) {
    snapshot.service.channel_allowed[index] = false;
    snapshot.service.channel_reason[index] = DenyReason::kTemperatureInvalid;
  }

  char buffer[kServicePageCapacity] = {};
  size_t length = 0;
  HYDRO_CHECK(formatServicePage(snapshot, "Нагреватель: заблокировано: температура недостоверна.",
                                false, buffer, sizeof(buffer), length));
  HYDRO_CHECK(length < kServicePageCapacity);
}

HYDRO_TEST(ServicePage, RejectionText_hasChannelAndReason) {
  char message[160] = {};
  hydro::web::formatServiceRejection(ServiceChannel::kHeater, DenyReason::kTemperatureInvalid,
                                     message, sizeof(message));
  HYDRO_CHECK(contains(message, "Нагреватель"));
  HYDRO_CHECK(contains(message, "температура недостоверна"));
}

HYDRO_TEST(ServicePage, ChannelLabels_areRussian) {
  HYDRO_CHECK_STREQ(hydro::web::serviceChannelLabel(ServiceChannel::kPump), "Насос");
  HYDRO_CHECK_STREQ(hydro::web::serviceChannelLabel(ServiceChannel::kCompressor), "Компрессор");
}