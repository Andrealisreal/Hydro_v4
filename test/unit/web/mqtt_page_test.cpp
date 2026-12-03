#include "hydro/web/mqtt_page.hpp"

#include <cstdio>
#include <cstring>

#include "test_framework.h"

namespace {

using hydro::web::formatMqttPage;
using hydro::web::kMqttPageCapacity;
using hydro::web::StatusSnapshot;

bool contains(const char* text, const char* fragment) {
  return std::strstr(text, fragment) != nullptr;
}

StatusSnapshot makeSnapshot() {
  StatusSnapshot snapshot{};
  std::snprintf(snapshot.firmware, sizeof(snapshot.firmware), "0.1.0");
  std::snprintf(snapshot.web_version, sizeof(snapshot.web_version), "0.2.0");
  std::snprintf(snapshot.ip, sizeof(snapshot.ip), "192.168.1.10");
  snapshot.mqtt.port = 21189;
  snapshot.mqtt.enabled = true;
  snapshot.mqtt.state = hydro::mqtt::ConnectionState::kConnected;
  snapshot.mqtt.last_connect_error = 0;
  snapshot.mqtt.last_tls_error = 0;
  std::snprintf(snapshot.mqtt.host, sizeof(snapshot.mqtt.host), "m6.wqtt.ru");
  std::snprintf(snapshot.mqtt.username, sizeof(snapshot.mqtt.username), "user");
  std::snprintf(snapshot.mqtt.device_id, sizeof(snapshot.mqtt.device_id), "hydro-01");
  std::snprintf(snapshot.mqtt.root_topic, sizeof(snapshot.mqtt.root_topic), "hydro");
  return snapshot;
}

}  // namespace

HYDRO_TEST(MqttPage, Format_containsRouteAndFields) {
  char buffer[kMqttPageCapacity] = {};
  size_t length = 0;
  HYDRO_CHECK(formatMqttPage(makeSnapshot(), nullptr, true, buffer, sizeof(buffer), length));
  HYDRO_CHECK(contains(buffer, "action=\"/api/mqtt\""));
  HYDRO_CHECK(contains(buffer, "name=\"host\""));
  HYDRO_CHECK(contains(buffer, "прошивка 0.1.0 · веб 0.2.0"));
  HYDRO_CHECK(contains(buffer, "name=\"root_topic\""));
  HYDRO_CHECK(contains(buffer, "m6.wqtt.ru"));
  HYDRO_CHECK(contains(buffer, "Код последней попытки"));
  HYDRO_CHECK(contains(buffer, "Код TLS"));
}

HYDRO_TEST(MqttPage, Format_neverRendersPassword) {
  StatusSnapshot snapshot = makeSnapshot();
  snapshot.mqtt.has_password = true;
  char buffer[kMqttPageCapacity] = {};
  size_t length = 0;
  HYDRO_CHECK(formatMqttPage(snapshot, nullptr, true, buffer, sizeof(buffer), length));
  HYDRO_CHECK(!contains(buffer, "secret"));
  HYDRO_CHECK(contains(buffer, "type=\"password\""));
}

HYDRO_TEST(MqttPage, Format_worstCase_fitsCapacity) {
  StatusSnapshot snapshot = makeSnapshot();
  std::memset(snapshot.mqtt.host, 'h', sizeof(snapshot.mqtt.host) - 1);
  snapshot.mqtt.host[sizeof(snapshot.mqtt.host) - 1] = '\0';
  std::memset(snapshot.mqtt.root_topic, 't', sizeof(snapshot.mqtt.root_topic) - 1);
  snapshot.mqtt.root_topic[sizeof(snapshot.mqtt.root_topic) - 1] = '\0';
  char buffer[kMqttPageCapacity] = {};
  size_t length = 0;
  HYDRO_CHECK(formatMqttPage(snapshot, "Ошибка сохранения", false, buffer, sizeof(buffer), length));
  HYDRO_CHECK(length < sizeof(buffer));
}

HYDRO_TEST(MqttPage, Format_pageDoesNotPollStatusWhileEditing) {
  char buffer[kMqttPageCapacity] = {};
  size_t length = 0;
  HYDRO_CHECK(formatMqttPage(makeSnapshot(), nullptr, true, buffer, sizeof(buffer), length));
  HYDRO_CHECK(!contains(buffer, "<script>"));
  HYDRO_CHECK(!contains(buffer, "POLL_MS=1000"));
  HYDRO_CHECK(!contains(buffer, "fetch('/api/status'"));
}