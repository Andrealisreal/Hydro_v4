#pragma once

#include <cstddef>

#include "hydro/settings/settings.hpp"
#include "hydro/settings/validation.hpp"

namespace hydro {
namespace web {

/// @brief Разобрать тело формы настроек.
///
/// @details Форма отправляется с `enctype="text/plain"`: браузер присылает по
/// строке `ключ=значение` на каждый параметр. Такой формат не зависит от
/// ограничений встроенного разбора аргументов `WebServer` (число аргументов
/// ограничено) и проверяется host-тестами целиком.
///
/// Все поля обязательны: отсутствие ключа — отказ, а не «оставить как было».
/// Иначе неполная отправка молча сбросила бы часть настроек.
///
/// @param body Тело запроса; nullptr трактуется как пустое.
/// @param length Длина тела, байт.
/// @param out Разобранный набор; заполняется только при успехе.
/// @param failed_field Поле, которого нет или значение которого не разобрано.
/// @return true, если разобраны все поля; диапазоны проверяются отдельно
/// через `settings::validate()`.
[[nodiscard]] bool parseSettingsForm(const char* body, size_t length, settings::Settings& out,
                                     settings::FieldId& failed_field) noexcept;

/// @brief Имя поля формы для сообщения об отказе.
/// @param field Идентификатор поля.
/// @return Ключ формы (например, `light_on`) либо `unknown`.
[[nodiscard]] const char* formFieldName(settings::FieldId field) noexcept;

}  // namespace web
}  // namespace hydro