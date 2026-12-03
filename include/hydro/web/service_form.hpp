#pragma once

#include <cstddef>

#include "hydro/service/service_mode.hpp"
#include "hydro/web/service_mailbox.hpp"

namespace hydro {
namespace web {

/// @brief Разобрать тело команды сервисного режима.
///
/// @details Форма отправляется как `text/plain`, одно поле `command`. Значение —
/// токен вида `fans_on`, `pump_off`, `all_off`, `exit`. Допускается передать
/// голый токен без `command=` — так удобнее проверять запросом вручную.
///
/// @param body Тело запроса; nullptr трактуется как пустое.
/// @param length Длина тела, байт.
/// @param action Разобранное действие.
/// @param channel Канал; для `all_off` и `exit` не изменяется.
/// @param on Включить (true) или выключить; для `all_off` и `exit` не изменяется.
/// @return false, если токен неизвестен.
[[nodiscard]] bool parseServiceCommand(const char* body, size_t length, ServiceAction& action,
                                       service::ServiceChannel& channel, bool& on) noexcept;

}  // namespace web
}  // namespace hydro