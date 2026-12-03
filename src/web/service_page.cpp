#include "hydro/web/service_page.hpp"

#include <cstdio>

#include "hydro/web/detail/alarm_banner.hpp"
#include "hydro/web/detail/page_assets.hpp"
#include "hydro/web/detail/text_buffer.hpp"

namespace hydro {
namespace web {
namespace {

using detail::TextBuffer;
using service::DenyReason;
using service::ServiceChannel;

/// @brief Длительность по-русски: «9 мин 12 с».
void formatDuration(uint32_t duration_ms, char* out, size_t capacity) noexcept {
  const uint32_t total_seconds = duration_ms / 1000U;
  const uint32_t minutes = total_seconds / 60U;
  const uint32_t seconds = total_seconds % 60U;
  if (minutes > 0) {
    std::snprintf(out, capacity, "%lu мин %lu с", static_cast<unsigned long>(minutes),
                  static_cast<unsigned long>(seconds));
  } else {
    std::snprintf(out, capacity, "%lu с", static_cast<unsigned long>(seconds));
  }
}

/// @brief Приписать строку канала с кнопками.
void appendChannelRow(TextBuffer& text, const StatusSnapshot& snapshot, ServiceChannel channel,
                      bool show_note) noexcept {
  const uint8_t index = static_cast<uint8_t>(channel);
  const bool on = snapshot.service.channel_on[index];
  const bool allowed = snapshot.service.channel_allowed[index];
  const DenyReason reason = snapshot.service.channel_reason[index];

  text.append("<div class=\"row\"><span class=\"name\">");
  text.append(serviceChannelLabel(channel));
  text.append("</span>");

  // Состояние: если канал включён, но защита его снимает — это видно сразу.
  text.append("<span id=\"v-service-");
  text.append(service::channelName(channel));
  text.append("-state\" class=\"state");
  if (on && allowed) {
    text.append(" ok\">включено</span>");
  } else if (on) {
    text.append(" bad\">снято защитой</span>");
  } else {
    text.append("\">выключено</span>");
  }

  text.append("<span><button id=\"v-service-");
  text.append(service::channelName(channel));
  text.append("-on\" name=\"command\" value=\"");
  text.append(service::channelName(channel));
  text.append("_on\"");
  if (!allowed) {
    text.append(" disabled");
  }
  text.append(">Вкл</button>");
  text.append("<button name=\"command\" value=\"");
  text.append(service::channelName(channel));
  text.append("_off\">Выкл</button>");
  text.append("</span>");

  if (show_note && !allowed) {
    text.append("<p class=\"reason\">");
    text.append(service::denyReasonText(reason));
    text.append("</p>");
  }
  text.append("</div>\n");
}

}  // namespace

const char* serviceChannelLabel(service::ServiceChannel channel) noexcept {
  switch (channel) {
    case ServiceChannel::kFans:
      return "Вентиляторы";
    case ServiceChannel::kPump:
      return "Насос";
    case ServiceChannel::kLight:
      return "Освещение";
    case ServiceChannel::kHeater:
      return "Нагреватель";
    case ServiceChannel::kCompressor:
      return "Компрессор";
    case ServiceChannel::kCount:
      break;
  }
  return "неизвестный канал";
}

void formatServiceRejection(service::ServiceChannel channel, service::DenyReason reason, char* out,
                            size_t capacity) noexcept {
  std::snprintf(out, capacity, "%s: %s.", serviceChannelLabel(channel),
                service::denyReasonText(reason));
}
bool formatServicePage(const StatusSnapshot& snapshot, const char* notice, bool notice_ok,
                       char* out, size_t capacity, size_t& length) noexcept {
  TextBuffer text(out, capacity);
  char value[48];

  text.append(
      "<!DOCTYPE html>\n<html lang=\"ru\">\n<head>\n<meta charset=\"utf-8\">\n"
      "<meta name=\"viewport\" content=\"width=device-width, initial-scale=1\">\n"
      "<meta http-equiv=\"cache-control\" content=\"no-store\">\n"
      "<title>Гидропоника — сервисный режим</title>\n<style>");
  text.append(detail::kPageCss);
  text.append(
      "</style>\n</head>\n<body>\n<header>\n<h1>Сервисный режим</h1>\n<div "
      "class=\"meta\">прошивка ");
  text.append(snapshot.firmware);
  text.append(" · веб ");
  text.append(snapshot.web_version);
  text.append(" · <span id=\"v-ip\">");
  text.append(snapshot.ip);
  text.append("</span></div>\n");
  text.append(detail::kPageNav);
  text.append("\n</header>\n");
  detail::appendAlarmBanner(text, snapshot);

  if (notice != nullptr && notice[0] != '\0') {
    text.append("<div class=\"notice ");
    text.append(notice_ok ? "ok" : "bad");
    text.append("\">");
    text.append(notice);
    text.append("</div>\n");
  }

  // Сеанс.
  text.append("<main>\n<section>\n<h2>Сеанс</h2>\n<dl>\n");
  if (snapshot.service.active) {
    formatDuration(snapshot.service.remaining_ms, value, sizeof(value));
    text.append("<dt>Состояние</dt><dd id=\"v-service-active\" class=\"ok\">активен</dd>\n");
    text.append("<dt>Осталось</dt><dd id=\"v-service-remaining\">");
    text.append(value);
    text.append("</dd>\n");
    text.append("<dt>Управление</dt><dd id=\"v-service-control\">ручное</dd>\n");
  } else {
    text.append("<dt>Состояние</dt><dd id=\"v-service-active\">не активен</dd>\n");
    text.append("<dt>Осталось</dt><dd id=\"v-service-remaining\">—</dd>\n");
    text.append("<dt>Управление</dt><dd id=\"v-service-control\">автоматика</dd>\n");
  }
  text.append("<dt>Команд в очереди</dt><dd id=\"v-service-pending\">");
  std::snprintf(value, sizeof(value), "%u",
                static_cast<unsigned>(snapshot.service.pending_commands));
  text.append(value);
  text.append("</dd>\n<dt>Отклонено защитой</dt><dd id=\"v-service-refused\">");
  std::snprintf(value, sizeof(value), "%lu",
                static_cast<unsigned long>(snapshot.service.refused_total));
  text.append(value);
  text.append("</dd>\n</dl>\n");

  text.append("<form method=\"post\" action=\"/api/service\" enctype=\"text/plain\">\n");
  text.append(
      "<div class=\"row\"><span class=\"name\">Разовый полив</span><span "
      "id=\"v-manual-watering\">");
  text.append(snapshot.service.manual_watering_allowed ? "доступен" : "заблокирован");
  text.append("</span><span><button name=\"command\" value=\"manual_watering\"");
  if (!snapshot.service.manual_watering_allowed) {
    text.append(" disabled");
  }
  text.append(">Запустить на <span id=\"v-manual-watering-run\">");
  std::snprintf(value, sizeof(value), "%u с", static_cast<unsigned>(snapshot.pump_run_seconds));
  text.append(value);
  text.append("</span></button></span><p class=\"reason\" id=\"v-manual-watering-reason\">");
  if (!snapshot.service.manual_watering_allowed) {
    text.append(service::denyReasonText(snapshot.service.manual_watering_reason));
  }
  text.append("</p></div>\n");
  text.append("</form>\n");

  text.append(
      "<p class=\"hint\">Ручной полив доступен только внутри действующего окна автополива и "
      "проходит все запреты защиты. Длительность берётся из текущей стадии; после запуска "
      "таймер фазы начинается заново.</p>\n");
  text.append(
      "<p class=\"hint\">Сеанс завершается сам через 10 минут после последней команды: "
      "управление возвращается автоматике, каналы выключаются.</p>\n");
  text.append("</section>\n");

  // Каналы.
  text.append("<section>\n<h2>Каналы</h2>\n");
  text.append("<form method=\"post\" action=\"/api/service\" enctype=\"text/plain\">\n");
  for (uint8_t index = 0; index < service::kServiceChannelCount; ++index) {
    appendChannelRow(text, snapshot, static_cast<ServiceChannel>(index), true);
  }
  text.append(
      "<div class=\"row\"><span class=\"name\">Все каналы</span><span></span><span>"
      "<button name=\"command\" value=\"all_off\">Выключить все</button></span></div>\n");
  text.append(
      "<div class=\"row\"><span class=\"name\">Сеанс</span><span></span><span>"
      "<button name=\"command\" value=\"exit\">Завершить</button></span></div>\n");
  text.append("</form>\n</section>\n");

  // Перезагрузка. Отдельная форма: действие необратимо и не относится к каналам.
  text.append("<section>\n<h2>Перезагрузка</h2>\n");
  text.append(
      "<form method=\"post\" action=\"/api/service\" enctype=\"text/plain\" "
      "onsubmit=\"return confirm('Перезагрузить контроллер? Нагрузки выключатся на время "
      "запуска.');\">\n");
  text.append(
      "<div class=\"row\"><span class=\"name\">Контроллер</span><span></span><span>"
      "<button name=\"command\" value=\"reboot\">Перезагрузить</button></span></div>\n");
  text.append("</form>\n");
  text.append(
      "<p class=\"hint\">Перезагрузка снимает защёлку низкого уровня и выключает нагрузки "
      "на время запуска. Автоматика возобновит работу после проверки датчиков и времени.</p>\n");
  text.append("</section>\n</main>\n");

  text.append(
      "<footer>Сервисный режим не отменяет защиту: при аварии низкого уровня насос и "
      "нагреватель не включаются, при недостоверной температуре нагрев запрещён.</footer>\n"
      "<script>");
  text.append(detail::kPageStatusPollScript);
  text.append("</script>\n</body>\n</html>\n");

  length = text.length();
  return text.ok();
}

}  // namespace web
}  // namespace hydro