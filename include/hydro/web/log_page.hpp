#pragma once

#include <cstddef>
#include <cstdint>

#include "hydro/log/log_record.hpp"
#include "hydro/web/status_snapshot.hpp"

namespace hydro {
namespace web {

/// @brief Ёмкость буфера страницы журнала, байт.
constexpr size_t kLogPageCapacity = 16384;

/// @brief Сколько последних записей показывает страница `/log`.
///
/// @details 120 записей по ~45 байт текста — около 5,4 КБ: страница остаётся в
/// пределах буфера, а оператору хватает свежей истории. Полный файл скачивается
/// по `/log.bin`.
constexpr uint8_t kLogPageRecords = 120;

/// @brief Сформировать страницу журнала (план §P12.3).
///
/// @param snapshot Снимок состояния: шапка и баннер аварий.
/// @param records Последние записи файла, от старых к новым.
/// @param count Число записей.
/// @param file_available Файл журнала доступен.
/// @param file_bytes Размер файла, байт.
/// @param out Буфер ответа.
/// @param capacity Размер буфера, байт.
/// @param length Сколько байт записано (без завершающего нуля).
/// @return false, если страница не поместилась целиком.
[[nodiscard]] bool formatLogPage(const StatusSnapshot& snapshot, const log::LogRecord* records,
                                 uint8_t count, bool file_available, uint32_t file_bytes, char* out,
                                 size_t capacity, size_t& length) noexcept;

}  // namespace web
}  // namespace hydro