#pragma once

#include <cstddef>

#include "hydro/web/status_snapshot.hpp"

namespace hydro {
namespace web {

/// @brief Ёмкость буфера ответа `/api/status`, байт.
///
/// @details Значение покрывает худший случай: максимальные числа, SSID из 32
/// знаков, все разделы. Проверяется host-тестом, поэтому при добавлении полей
/// нехватка буфера выяснится до прошивки.
constexpr size_t kStatusJsonCapacity = 12288;

/// @brief Сформировать снимок состояния в JSON.
///
/// @details Поля и их имена зафиксированы в `docs/API.md`: веб-страница и
/// внешние потребители опираются на них. Порядок полей стабилен, чтобы diff
/// ответов оставался читаемым.
///
/// @param snapshot Снимок состояния.
/// @param out Буфер ответа.
/// @param capacity Размер буфера, байт.
/// @param length Сколько байт записано (без завершающего нуля).
/// @return `false`, если ответ не поместился целиком; в этом случае отдавать
/// обрезанный JSON нельзя — потребитель получит синтаксическую ошибку.
[[nodiscard]] bool formatStatusJson(const StatusSnapshot& snapshot, char* out, size_t capacity,
                                    size_t& length) noexcept;

}  // namespace web
}  // namespace hydro
