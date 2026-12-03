#include "hydro/web/mqtt_page.hpp"

#include <cstdio>

#include "hydro/web/detail/alarm_banner.hpp"
#include "hydro/web/detail/page_assets.hpp"
#include "hydro/web/detail/text_buffer.hpp"

namespace hydro {
namespace web {
namespace {

using detail::TextBuffer;

const char* stateText(mqtt::ConnectionState state) noexcept {
  switch (state) {
    case mqtt::ConnectionState::kDisabled:
      return "выключен";
    case mqtt::ConnectionState::kWaitingForWifi:
      return "ожидание Wi-Fi";
    case mqtt::ConnectionState::kConnecting:
      return "подключение";
    case mqtt::ConnectionState::kConnected:
      return "подключён";
    case mqtt::ConnectionState::kBackoff:
      return "ожидание повторной попытки";
  }
  return "неизвестно";
}

void appendInput(TextBuffer& text, const char* label, const char* name, const char* type,
                 const char* value, const char* attributes, const char* hint,
                 bool required) noexcept {
  text.append("<label class=\"field\"><span>");
  text.append(label);
  text.append("</span><input type=\"");
  text.append(type);
  text.append("\" name=\"");
  text.append(name);
  text.append("\" value=\"");
  text.append(value);
  text.append("\"");
  if (attributes != nullptr) {
    text.append(" ");
    text.append(attributes);
  }
  text.append(required ? "\" required></label>\n" : "\"></label>\n");
  if (hint != nullptr) {
    text.append("<p class=\"hint\">");
    text.append(hint);
    text.append("</p>\n");
  }
}

void appendHtmlText(TextBuffer& text, const char* value) noexcept {
  if (value == nullptr) {
    return;
  }
  for (const char* cursor = value; *cursor != '\0'; ++cursor) {
    switch (*cursor) {
      case '&':
        text.append("&amp;");
        break;
      case '<':
        text.append("&lt;");
        break;
      case '>':
        text.append("&gt;");
        break;
      case '"':
        text.append("&quot;");
        break;
      case '\'':
        text.append("&#39;");
        break;
      default:
        text.appendf("%c", *cursor);
        break;
    }
  }
}

}  // namespace

const char* mqttFieldLabel(mqtt::FieldId field) noexcept {
  switch (field) {
    case mqtt::FieldId::kNone:
      return "MQTT-настройки";
    case mqtt::FieldId::kSchemaVersion:
      return "версия схемы MQTT";
    case mqtt::FieldId::kEnabled:
      return "включение MQTT";
    case mqtt::FieldId::kHost:
      return "адрес брокера";
    case mqtt::FieldId::kPort:
      return "порт брокера";
    case mqtt::FieldId::kUsername:
      return "логин брокера";
    case mqtt::FieldId::kPassword:
      return "пароль брокера";
    case mqtt::FieldId::kDeviceId:
      return "идентификатор установки";
    case mqtt::FieldId::kRootTopic:
      return "корневой MQTT-топик";
  }
  return "MQTT-настройки";
}

void formatMqttFieldRejection(mqtt::FieldId field, char* out, size_t capacity) noexcept {
  std::snprintf(out, capacity, "Сохранение отклонено: %s. Проверьте значение.",
                mqttFieldLabel(field));
}

bool formatMqttPage(const StatusSnapshot& snapshot, const char* notice, bool notice_ok, char* out,
                    size_t capacity, size_t& length) noexcept {
  TextBuffer text(out, capacity);
  char port[8];
  std::snprintf(port, sizeof(port), "%u", static_cast<unsigned>(snapshot.mqtt.port));

  text.append(
      "<!DOCTYPE html>\n<html lang=\"ru\">\n<head>\n<meta charset=\"utf-8\">\n"
      "<meta name=\"viewport\" content=\"width=device-width, initial-scale=1\">\n"
      "<meta http-equiv=\"cache-control\" content=\"no-store\">\n"
      "<title>Гидропоника — MQTT</title>\n<style>");
  text.append(detail::kPageCss);
  text.append("</style>\n</head>\n<body>\n<header><h1>MQTT</h1><div class=\"meta\">прошивка ");
  text.append(snapshot.firmware);
  text.append(" · веб ");
  text.append(snapshot.web_version);
  text.append(" · ");
  text.append(snapshot.ip);
  text.append("</div>\n");
  text.append(detail::kPageNav);
  text.append("</header>\n");
  detail::appendAlarmBanner(text, snapshot);
  if (notice != nullptr && notice[0] != '\0') {
    text.append("<div class=\"notice ");
    text.append(notice_ok ? "ok" : "bad");
    text.append("\">");
    text.append(notice);
    text.append("</div>\n");
  }

  text.append("<main><section><h2>Состояние MQTT</h2><dl>");
  text.append("<dt>Состояние</dt><dd id=\"v-mqtt-state\">");
  text.append(stateText(snapshot.mqtt.state));
  text.append("</dd><dt>Публикаций с ошибкой</dt><dd>");
  text.appendf("%lu", static_cast<unsigned long>(snapshot.mqtt.publish_failures));
  text.append("</dd><dt>Переподключений</dt><dd>");
  text.appendf("%lu", static_cast<unsigned long>(snapshot.mqtt.reconnects));
  text.append("</dd><dt>Код последней попытки</dt><dd>");
  text.appendf("%ld", static_cast<long>(snapshot.mqtt.last_connect_error));
  text.append("</dd><dt>Код TLS</dt><dd>");
  text.appendf("%ld", static_cast<long>(snapshot.mqtt.last_tls_error));
  text.append(
      "</dd></dl><p class=\"hint\">0 — подключено; 4/5 — отказ в "
      "аутентификации; отрицательные коды — ошибка сети или TLS. Код TLS "
      "берётся из WiFiClientSecure.</p></section>\n");

  text.append(
      "<form class=\"grid\" method=\"post\" action=\"/api/mqtt\" enctype=\"text/plain\" "
      "accept-charset=\"utf-8\">\n<section><h2>Подключение к брокеру</h2>");
  text.append(
      "<label class=\"field\"><span>MQTT включён</span><select name=\"enabled\"><option "
      "value=\"on\"");
  if (snapshot.mqtt.enabled) {
    text.append(" selected");
  }
  text.append(">включён</option><option value=\"off\"");
  if (!snapshot.mqtt.enabled) {
    text.append(" selected");
  }
  text.append(">выключен</option></select></label>\n");
  text.append(
      "<label class=\"field\"><span>Адрес брокера</span><input type=\"text\" name=\"host\" "
      "value=\"");
  appendHtmlText(text, snapshot.mqtt.host);
  text.append(
      "\" maxlength=\"95\" autocapitalize=\"none\"></label><p class=\"hint\">Только имя DNS или "
      "IPv4; TLS обязателен.</p>\n");
  appendInput(text, "Порт TLS", "port", "number", port, "min=\"1\" max=\"65535\"", nullptr, true);
  text.append(
      "<label class=\"field\"><span>Логин</span><input type=\"text\" name=\"username\" value=\"");
  appendHtmlText(text, snapshot.mqtt.username);
  text.append("\" maxlength=\"63\" autocapitalize=\"none\"></label>\n");
  appendInput(text, "Пароль", "password", "password", "",
              "maxlength=\"63\" autocomplete=\"new-password\"",
              "Пароль никогда не показывается обратно: введите его заново.", false);
  text.append(
      "<label class=\"field\"><span>Идентификатор установки</span><input type=\"text\" "
      "name=\"device_id\" value=\"");
  appendHtmlText(text, snapshot.mqtt.device_id);
  text.append(
      "\" maxlength=\"31\" autocapitalize=\"none\" required></label><p class=\"hint\">Латинские "
      "буквы, цифры, дефис или подчёркивание.</p>\n");
  text.append(
      "<label class=\"field\"><span>Корневой MQTT-топик</span><input type=\"text\" "
      "name=\"root_topic\" value=\"");
  appendHtmlText(text, snapshot.mqtt.root_topic);
  text.append(
      "\" maxlength=\"95\" autocapitalize=\"none\" required></label><p class=\"hint\">Например: "
      "hydro. Публикации идут в root/device_id/….</p>\n");
  text.append(
      "</section><div class=\"submit\"><button type=\"submit\">Сохранить "
      "MQTT</button></div></form></main>\n<footer>Публикуются только телеметрия и события. Команды "
      "управления через MQTT отсутствуют. Автоматическое обновление отключено, чтобы поля "
      "подключения не изменялись во время ввода.</footer>\n</body>\n</html>\n");
  length = text.length();
  return text.ok();
}

}  // namespace web
}  // namespace hydro