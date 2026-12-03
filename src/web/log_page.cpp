#include "hydro/web/log_page.hpp"

#include <cstdio>

#include "hydro/log/log_record.hpp"
#include "hydro/web/detail/alarm_banner.hpp"
#include "hydro/web/detail/page_assets.hpp"
#include "hydro/web/detail/text_buffer.hpp"

namespace hydro {
namespace web {

bool formatLogPage(const StatusSnapshot& snapshot, const log::LogRecord* records, uint8_t count,
                   bool file_available, uint32_t file_bytes, char* out, size_t capacity,
                   size_t& length) noexcept {
  detail::TextBuffer text(out, capacity);
  char value[32];

  text.append(
      "<!DOCTYPE html>\n<html lang=\"ru\">\n<head>\n<meta charset=\"utf-8\">\n"
      "<meta name=\"viewport\" content=\"width=device-width, initial-scale=1\">\n"
      "<meta http-equiv=\"cache-control\" content=\"no-store\">\n"
      "<title>Гидропоника — журнал</title>\n<style>");
  text.append(detail::kPageCss);
  text.append(
      "</style>\n</head>\n<body>\n<header>\n<h1>Журнал</h1>\n<div class=\"meta\">прошивка ");
  text.append(snapshot.firmware);
  text.append(" · веб ");
  text.append(snapshot.web_version);
  text.append(" · <span id=\"v-ip\">");
  text.append(snapshot.ip);
  text.append("</span></div>\n");
  text.append(detail::kPageNav);
  text.append("\n</header>\n");
  detail::appendAlarmBanner(text, snapshot);

  text.append("<main>\n<section>\n<h2>Последние события</h2>\n<dl>\n");
  if (file_available) {
    std::snprintf(value, sizeof(value), "%lu КБ", static_cast<unsigned long>(file_bytes / 1024U));
    text.append("<dt>Файл журнала</dt><dd>");
    text.append(value);
    text.append("</dd>\n");
    std::snprintf(value, sizeof(value), "%u", static_cast<unsigned>(count));
    text.append("<dt>Показано записей</dt><dd>");
    text.append(value);
    text.append("</dd>\n");
    text.append("<dt>Скачать</dt><dd><a href=\"/log.bin\">log.bin</a></dd>\n");
  } else {
    text.append("<dt>Файл журнала</dt><dd class=\"bad\">недоступен</dd>\n");
  }
  std::snprintf(value, sizeof(value), "%lu", static_cast<unsigned long>(snapshot.log_dropped));
  text.append("<dt>Вытеснено из кольца</dt><dd>");
  text.append(value);
  text.append("</dd>\n</dl>\n");

  if (!file_available) {
    text.append(
        "<p class=\"hint\">Файловая система не смонтирована: журнал доступен только в RAM, "
        "через Serial и Telnet.</p>\n");
  } else if (count == 0) {
    text.append("<p class=\"hint\">Файл пуст: события появятся после первых записей.</p>\n");
  } else {
    text.append("<pre class=\"log\" id=\"v-log-records\">");
    char line[log::kLogLineSize];
    for (uint8_t index = 0; index < count; ++index) {
      const uint16_t line_length = log::formatRecord(records[index], line, sizeof(line));
      if (line_length == 0) {
        continue;
      }
      text.append(line);
    }
    text.append("</pre>\n");
  }

  text.append(
      "</section>\n</main>\n<footer>Время в журнале — местное время установки; пока часы "
      "недостоверны, вместо даты стоит «---- -- -- --:--:--». Второе число — "
      "миллисекунды от запуска контроллера. Каждый запуск добавляет строку boot."
      "</footer>\n<script>");
  text.append(detail::kPageStatusPollScript);
  text.append("</script>\n</body>\n</html>\n");

  length = text.length();
  return text.ok();
}

}  // namespace web
}  // namespace hydro