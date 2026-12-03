#include "hydro/web/wifi_page.hpp"

#include <cstdio>

#include "hydro/web/detail/alarm_banner.hpp"
#include "hydro/web/detail/page_assets.hpp"
#include "hydro/web/detail/text_buffer.hpp"

namespace hydro {
namespace web {
namespace {

using detail::TextBuffer;

void appendHtmlAttribute(TextBuffer& text, const char* value) noexcept {
  if (value == nullptr) {
    return;
  }
  for (const char* cursor = value; *cursor != '\0'; ++cursor) {
    switch (*cursor) {
      case '&':
        text.append("&amp;");
        break;
      case '"':
        text.append("&quot;");
        break;
      case '<':
        text.append("&lt;");
        break;
      case '>':
        text.append("&gt;");
        break;
      case '\'':
        text.append("&#39;");
        break;
      default:
        text.appendChar(*cursor);
        break;
    }
  }
}

void appendInput(TextBuffer& text, const char* label, const char* name, const char* type,
                 const char* value, const char* attributes) noexcept {
  text.append("<label class=\"field\"><span>");
  text.append(label);
  text.append("</span><input type=\"");
  text.append(type);
  text.append("\" name=\"");
  text.append(name);
  text.append("\" value=\"");
  appendHtmlAttribute(text, value);
  text.append("\"");
  if (attributes != nullptr) {
    text.append(" ");
    text.append(attributes);
  }
  text.append("></label>\n");
}

}  // namespace

bool formatWifiPage(const StatusSnapshot& snapshot, const char* notice, bool notice_ok, char* out,
                    size_t capacity, size_t& length) noexcept {
  TextBuffer text(out, capacity);
  text.append(
      "<!DOCTYPE html>\n<html lang=\"ru\">\n<head><meta charset=\"utf-8\">\n"
      "<meta name=\"viewport\" content=\"width=device-width, initial-scale=1\">\n"
      "<meta http-equiv=\"cache-control\" content=\"no-store\">\n"
      "<title>Гидропоника — сеть</title><style>");
  text.append(detail::kPageCss);
  text.append("</style></head><body><header><h1>Сеть Wi-Fi</h1><div class=\"meta\">IP: ");
  text.append(snapshot.ip);
  text.append("</div>");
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

  text.append(
      "<main><form class=\"grid\" method=\"post\" action=\"/api/wifi\" "
      "enctype=\"text/plain\"><section><h2>Сети станции</h2>\n");
  for (uint8_t index = 0; index < net::kWifiMaxProfiles; ++index) {
    char label[32];
    char name[20];
    std::snprintf(label, sizeof(label), "Сеть %u, SSID", static_cast<unsigned>(index + 1U));
    std::snprintf(name, sizeof(name), "ssid%u", static_cast<unsigned>(index));
    appendInput(text, label, name, "text", snapshot.wifi_profile_ssids[index],
                "maxlength=\"32\" autocomplete=\"off\"");
    std::snprintf(label, sizeof(label), "Сеть %u, пароль", static_cast<unsigned>(index + 1U));
    std::snprintf(name, sizeof(name), "password%u", static_cast<unsigned>(index));
    appendInput(text, label, name, "password", "",
                "maxlength=\"63\" autocomplete=\"new-password\"");
    text.append("<p class=\"hint\">Пустой пароль сохраняет пароль прежнего SSID.</p>\n");
  }
  text.append(
      "<p class=\"hint\">ESP32 работает только с Wi-Fi 2,4 ГГц. Нужна хотя бы одна "
      "сеть.</p>\n</section>");
  text.append("<section><h2>Пароль точки настройки</h2>\n");
  appendInput(text, "Новый пароль SoftAP", "ap_password", "password", "",
              "minlength=\"8\" maxlength=\"63\" autocomplete=\"new-password\"");
  appendInput(text, "Повтор нового пароля", "ap_password_confirm", "password", "",
              "minlength=\"8\" maxlength=\"63\" autocomplete=\"new-password\"");
  text.append(
      "<p class=\"hint\">На первом запуске и после WIFI_RESET используется пароль "
      "12345678. Пустые поля сохраняют текущий пароль. Пароль не показывается обратно.</p>\n");
  if (snapshot.wifi_provisioning) {
    text.append("<p class=\"hint\">Сейчас включена точка настройки ");
    appendHtmlAttribute(text, snapshot.wifi_ap_ssid);
    text.append(". После сохранения контроллер отключит её и подключится к указанным сетям.</p>\n");
  }
  text.append(
      "</section><div class=\"submit\"><button type=\"submit\">Сохранить и "
      "подключиться</button></div></form></main>\n");
  text.append(
      "<footer>Сетевые пароли не выводятся в журнал, API состояния и HTML. "
      "Для аварийного возврата к этому мастеру используйте USB-команду "
      "WIFI_RESET.</footer></body></html>\n");
  length = text.length();
  return text.ok();
}

}  // namespace web
}  // namespace hydro