#include "hydro/web/mqtt_form.hpp"

#include <string>

#include "test_framework.h"

namespace {

using hydro::mqtt::FieldId;
using hydro::mqtt::MqttSettings;
using hydro::web::mqttFormFieldName;
using hydro::web::parseMqttForm;

std::string validBody() {
  return "enabled=on\n"
         "host=m6.wqtt.ru\n"
         "port=21189\n"
         "username=user\n"
         "password=secret\n"
         "device_id=hydro-01\n"
         "root_topic=hydro\n";
}

bool parse(const std::string& body, MqttSettings& out, FieldId& failed) {
  return parseMqttForm(body.c_str(), body.size(), out, failed);
}

}  // namespace

HYDRO_TEST(MqttForm, Parse_validBody_fillsSettings) {
  MqttSettings settings{};
  FieldId failed = FieldId::kNone;
  HYDRO_CHECK(parse(validBody(), settings, failed));
  HYDRO_CHECK(settings.enabled);
  HYDRO_CHECK_STREQ(settings.host, "m6.wqtt.ru");
  HYDRO_CHECK_EQ(settings.port, 21189);
  HYDRO_CHECK_STREQ(settings.password, "secret");
}

HYDRO_TEST(MqttForm, Parse_passwordWithAmpersand_keepsCompleteValue) {
  MqttSettings settings{};
  FieldId failed = FieldId::kNone;
  const std::string body =
      "enabled=on\n"
      "host=broker.example\n"
      "port=8883\n"
      "username=user\n"
      "password=part-one&part-two=tail\n"
      "device_id=hydro\n"
      "root_topic=hydro\n";
  HYDRO_CHECK(parse(body, settings, failed));
  HYDRO_CHECK_STREQ(settings.password, "part-one&part-two=tail");
}

HYDRO_TEST(MqttForm, Parse_offWithEmptyConnection_isAccepted) {
  MqttSettings settings{};
  FieldId failed = FieldId::kNone;
  const std::string body =
      "enabled=off\nport=8883\nusername=\npassword=\n"
      "host=\ndevice_id=hydro\nroot_topic=hydro\n";
  HYDRO_CHECK(parse(body, settings, failed));
  HYDRO_CHECK(!settings.enabled);
}

HYDRO_TEST(MqttForm, Parse_missingPassword_isRejected) {
  MqttSettings settings{};
  FieldId failed = FieldId::kNone;
  HYDRO_CHECK(
      !parse("enabled=on\nhost=broker\nport=8883\nusername=user\n"
             "device_id=hydro\nroot_topic=hydro\n",
             settings, failed));
  HYDRO_CHECK_EQ(static_cast<int>(failed), static_cast<int>(FieldId::kPassword));
}

HYDRO_TEST(MqttForm, Parse_portOverflow_isRejected) {
  MqttSettings settings{};
  FieldId failed = FieldId::kNone;
  HYDRO_CHECK(
      !parse("enabled=on\nhost=broker\nport=65536\nusername=\npassword=\n"
             "device_id=hydro\nroot_topic=hydro\n",
             settings, failed));
  HYDRO_CHECK_EQ(static_cast<int>(failed), static_cast<int>(FieldId::kPort));
}

HYDRO_TEST(MqttForm, FieldName_knownField_returnsStableKey) {
  HYDRO_CHECK_STREQ(mqttFormFieldName(FieldId::kRootTopic), "root_topic");
  HYDRO_CHECK_STREQ(mqttFormFieldName(FieldId::kNone), "unknown");
}