#pragma once

#include <cstddef>

#include "hydro/service/service_mode.hpp"
#include "hydro/web/status_snapshot.hpp"

namespace hydro {
namespace web {

/// @brief Ёмкость буфера страницы сервисного режима, байт.
constexpr size_t kServicePageCapacity = 16384;

/// @brief Сформировать страницу сервисного режима (план §P11).
///
/// @details Пять каналов с кнопками «включить/выключить», остаток сеанса и
/// причина отказа рядом с заблокированным каналом. Разрешения берутся из
/// снимка: их считает цикл управления той же функцией, которой пользуется
/// исполнитель команд, поэтому страница не может обещать недоступное.
///
/// @param snapshot Снимок состояния.
/// @param notice Сообщение о результате последней команды либо nullptr.
/// @param notice_ok true — успех, false — отказ.
/// @param out Буфер ответа.
/// @param capacity Размер буфера, байт.
/// @param length Сколько байт записано (без завершающего нуля).
/// @return false, если страница не поместилась целиком.
[[nodiscard]] bool formatServicePage(const StatusSnapshot& snapshot, const char* notice,
                                     bool notice_ok, char* out, size_t capacity,
                                     size_t& length) noexcept;

/// @brief Русское название канала.
[[nodiscard]] const char* serviceChannelLabel(service::ServiceChannel channel) noexcept;

/// @brief Текст отказа для страницы: канал и причина.
void formatServiceRejection(service::ServiceChannel channel, service::DenyReason reason, char* out,
                            size_t capacity) noexcept;

}  // namespace web
}  // namespace hydro