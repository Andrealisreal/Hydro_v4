#pragma once

namespace hydro {
namespace web {
namespace detail {

/// @brief Общая таблица стилей страниц (во Flash).
extern const char kPageCss[];

/// @brief Скрипт опроса `/api/status` и обновления значений страницы.
///
/// @details Страница остаётся рабочей и без скрипта: значения приходят уже
/// вписанными в HTML. Скрипт обновляет их раз в секунду, не перезагружая
/// страницу (план §4.2.2).
extern const char kStatusPollScript[];

/// @brief Облегчённый скрипт обновления операторского монитора.
extern const char kMonitorStatusPollScript[];

/// @brief Неблокирующий опрос `/api/status` для сервисной и журнальной страниц.
extern const char kPageStatusPollScript[];

/// @brief Общая навигация по страницам веб-интерфейса.
extern const char kPageNav[];

}  // namespace detail
}  // namespace web
}  // namespace hydro