#pragma once

#include <cstddef>

#include "hydro/settings/settings.hpp"
#include "hydro/settings/validation.hpp"
#include "hydro/web/status_snapshot.hpp"

namespace hydro {
namespace web {

/// @brief Ёмкость буфера страницы настроек, байт.
///
/// @details 29 полей с русскими подписями и общими стилями: реальный размер
/// около 7 КБ (кириллица — два байта на символ). Худший случай проверяется
/// host-тестом.
constexpr size_t kSettingsPageCapacity = 24576;

/// @brief Сформировать страницу настроек (план §P10).
///
/// @details Форма отправляется методом POST на `/api/settings` с
/// `enctype="text/plain"` и без JavaScript: страница работает в любом браузере
/// и в режиме чтения. Значения подставляются из снимка состояния, поэтому
/// страница показывает то, что действительно действует.
///
/// @param snapshot Снимок состояния: настройки и признаки аварий.
/// @param notice Сообщение о результате предыдущей попытки либо nullptr.
/// @param notice_ok true — сообщение об успехе, false — об отказе.
/// @param out Буфер ответа.
/// @param capacity Размер буфера, байт.
/// @param length Сколько байт записано (без завершающего нуля).
/// @return false, если страница не поместилась целиком.
[[nodiscard]] bool formatSettingsPage(const StatusSnapshot& snapshot, const char* notice,
                                      bool notice_ok, char* out, size_t capacity,
                                      size_t& length) noexcept;

/// @brief Человеческое название поля настроек.
/// @param field Идентификатор поля.
/// @return Подпись на русском для сообщения об отказе.
[[nodiscard]] const char* settingsFieldLabel(settings::FieldId field) noexcept;

/// @brief Текст отказа с названием поля.
/// @param field Поле, не прошедшее проверку.
/// @param out Буфер сообщения.
/// @param capacity Размер буфера, байт.
void formatFieldRejection(settings::FieldId field, char* out, size_t capacity) noexcept;

}  // namespace web
}  // namespace hydro