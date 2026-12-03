#pragma once

#include <cstddef>

#include "hydro/web/status_snapshot.hpp"

namespace hydro {
namespace web {

/// @brief Ёмкость буфера страницы монитора, байт.
///
/// @details Страница содержит только операторское состояние и собирается
/// целиком в статическом буфере без динамической памяти.
constexpr size_t kMonitorPageCapacity = 18432;

/// @brief Сформировать страницу монитора (план §P9, §4.2).
///
/// @details Значения вписываются в HTML при формировании ответа, поэтому
/// страница читается и без JavaScript. Скрипт лишь обновляет те же значения
/// раз в секунду через `/api/status`, не перезагружая страницу.
///
/// @param snapshot Снимок состояния.
/// @param out Буфер ответа.
/// @param capacity Размер буфера, байт.
/// @param length Сколько байт записано (без завершающего нуля).
/// @return `false`, если страница не поместилась целиком.
[[nodiscard]] bool formatMonitorPage(const StatusSnapshot& snapshot, char* out, size_t capacity,
                                     size_t& length) noexcept;

}  // namespace web
}  // namespace hydro
