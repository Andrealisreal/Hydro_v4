#pragma once

#include <cstdio>

#include "hydro/web/detail/text_buffer.hpp"
#include "hydro/web/status_snapshot.hpp"

namespace hydro {
namespace web {
namespace detail {

/// @brief Приписать баннер аварий.
///
/// @details Баннер присутствует всегда, чтобы скрипт мог его показать и скрыть;
/// при аварии он виден сразу при загрузке страницы, даже без JavaScript.
/// Формулировки совпадают со скриптом `kStatusPollScript`. Баннер обязателен на
/// всех страницах (AGENTS.md §9.3.9), поэтому вынесен в общий заголовок.
inline void appendAlarmBanner(TextBuffer& text, const StatusSnapshot& snapshot) noexcept {
  const bool clock_problem = snapshot.time_suspect || !snapshot.time_reliable;
  const bool any_alarm =
      snapshot.alarm_low_level || snapshot.i2c_critical || snapshot.overflow || clock_problem;
  if (!any_alarm) {
    text.append("<div id=\"alarm\" class=\"alarm\" hidden></div>\n");
    return;
  }
  text.append("<div id=\"alarm\" class=\"alarm\">");
  bool written = false;
  if (snapshot.alarm_low_level) {
    text.append(
        "АВАРИЯ: низкий уровень жидкости — насос и нагреватель заблокированы до перезапуска "
        "контроллера.");
    written = true;
  }
  if (snapshot.i2c_critical) {
    if (written) {
      text.append(" ");
    }
    text.append("Потерян модуль нагрузок 0x09 или 0x10 — нагрузки в безопасном состоянии.");
    written = true;
  }
  if (snapshot.overflow) {
    if (written) {
      text.append(" ");
    }
    text.append("Перелив: сработал поплавок максимума, автоматика работает штатно.");
    written = true;
  }
  // Часы: отдельная предупреждающая строка. Пока идёт карантин, автоматика ещё
  // работает, поэтому это предупреждение, а не авария.
  if (!snapshot.time_reliable) {
    if (written) {
      text.append(" ");
    }
    text.append("Время недостоверно: автополив и расписания остановлены.");
  } else if (snapshot.time_network_fallback) {
    if (written) {
      text.append(" ");
    }
    text.append("RTC не отвечает: расписания работают по NTP, до остановки автоматики ");
    char minutes[8];
    const uint32_t left_ms = snapshot.time_grace_remaining_ms;
    const uint32_t left_minutes = (left_ms + 59999u) / 60000u;
    std::snprintf(minutes, sizeof(minutes), "%u", static_cast<unsigned>(left_minutes));
    text.append(minutes);
    text.append(" мин.");
  } else if (snapshot.time_suspect) {
    if (written) {
      text.append(" ");
    }
    text.append("Часы не отвечают: время удерживается, до перехода на NTP ");
    char minutes[8];
    const uint32_t left_ms = snapshot.time_grace_remaining_ms;
    const uint32_t left_minutes = (left_ms + 59999u) / 60000u;
    std::snprintf(minutes, sizeof(minutes), "%u", static_cast<unsigned>(left_minutes));
    text.append(minutes);
    text.append(" мин.");
  }
  text.append("</div>\n");
}

}  // namespace detail
}  // namespace web
}  // namespace hydro