#pragma once

#include <cstddef>

#include "hydro/web/status_snapshot.hpp"

namespace hydro {
namespace web {

/// @brief Ёмкость буфера страницы диагностики, байт.
///
/// @details Страница содержит подробные сведения о шинах, памяти, сети,
/// журнале и MQTT. Она формируется в статическом буфере и проверяется host-
/// тестом на снимке с максимальными значениями.
constexpr size_t kDiagnosticsPageCapacity = 32768;

/// @brief Сформировать страницу технической диагностики.
///
/// @details Значения вписываются в HTML при формировании ответа, поэтому
/// страница остаётся читаемой при выключенном JavaScript. Скрипт обновляет
/// те же значения через `/api/status`, не обращаясь к контроллеру напрямую.
///
/// @param snapshot Снимок состояния.
/// @param out Буфер ответа.
/// @param capacity Размер буфера, байт.
/// @param length Сколько байт записано без завершающего нуля.
/// @return `false`, если страница не поместилась целиком.
[[nodiscard]] bool formatDiagnosticsPage(const StatusSnapshot& snapshot, char* out, size_t capacity,
                                         size_t& length) noexcept;

}  // namespace web
}  // namespace hydro