#pragma once

#include <cstdint>

namespace hydro {
namespace time {

/// @brief Минимальный достоверный год.
///
/// @details DS1307 при севшей батарее отдаёт 2000-01-01; такие значения
/// считаются недостоверными (план §3.7.4).
constexpr uint16_t kMinValidYear = 2024;

/// @brief Максимальный достоверный год.
constexpr uint16_t kMaxValidYear = 2100;

/// @brief Дата и время без часового пояса.
struct DateTime {
  uint16_t year;   ///< Год, 2024…2100.
  uint8_t month;   ///< Месяц, 1…12.
  uint8_t day;     ///< День, 1…31 (по месяцу).
  uint8_t hour;    ///< Часы, 0…23.
  uint8_t minute;  ///< Минуты, 0…59.
  uint8_t second;  ///< Секунды, 0…59.
};

/// @brief Год високосный.
[[nodiscard]] bool isLeapYear(uint16_t year) noexcept;

/// @brief Число дней в месяце.
/// @param year Год (влияет на февраль).
/// @param month Месяц, 1…12; при неверном значении возвращается 0.
[[nodiscard]] uint8_t daysInMonth(uint16_t year, uint8_t month) noexcept;

/// @brief Значение лежит в допустимых пределах календаря и диапазоне годов.
[[nodiscard]] bool isValid(const DateTime& value) noexcept;

/// @brief Число полных суток между двумя датами.
/// @param from Начальная дата (должна быть допустимой).
/// @param to Конечная дата (должна быть допустимой).
/// @return Разница в сутках; отрицательна, если `to` раньше `from`.
///
/// @details Считается по календарю (алгоритм «days from civil»): учитываются
/// високосные годы и разная длина месяцев. Время суток игнорируется.
[[nodiscard]] int32_t daysBetween(const DateTime& from, const DateTime& to) noexcept;

/// @brief Разница между моментами в секундах (`to` − `from`).
///
/// @details Нужна, чтобы отличить нормальный ход часов от скачка: DS1307 с
/// севшей батареей отдаёт правдоподобные, но неверные даты, и по ним видно
/// «прыжок» на месяцы между двумя чтениями.
///
/// @param from Начальный момент (должен быть допустимым).
/// @param to Конечный момент (должен быть допустимым).
/// @return Разница в секундах; 0, если хотя бы один момент недопустим.
[[nodiscard]] int32_t secondsBetween(const DateTime& from, const DateTime& to) noexcept;

/// @brief День недели по ISO: 1 — понедельник, 7 — воскресенье.
/// @return 1…7 либо 0, если дата недопустима.
[[nodiscard]] uint8_t weekdayIso(const DateTime& value) noexcept;

/// @brief Сравнить моменты времени.
/// @return -1 если lhs раньше, 0 если равны, 1 если lhs позже.
[[nodiscard]] int compare(const DateTime& lhs, const DateTime& rhs) noexcept;

/// @brief Сдвинуть момент времени на заданное число минут.
///
/// @details Учитывает переходы через границы часов, суток, месяцев и лет.
/// Отрицательное смещение допустимо. Секунды сохраняются.
///
/// @param value Исходный момент; должен быть допустимым.
/// @param minutes Смещение в минутах.
/// @return Сдвинутый момент; при недопустимом исходе возвращается он же.
[[nodiscard]] DateTime addMinutes(const DateTime& value, int32_t minutes) noexcept;

/// @brief Сдвинуть момент времени на заданное число секунд.
///
/// @details Нужен, чтобы часы продолжали идти между чтениями источника: между
/// опросами время считается по `millis()`, иначе при отказе RTC оно застывает и
/// расписания работают по неподвижному моменту.
///
/// @param value Исходный момент; должен быть допустимым.
/// @param seconds Смещение в секундах; отрицательное допустимо.
/// @return Сдвинутый момент; при недопустимом исходе возвращается он же.
[[nodiscard]] DateTime addSeconds(const DateTime& value, int32_t seconds) noexcept;

/// @brief Секунды от 2000-01-01 00:00:00 до момента.
///
/// @details Компактное представление местного времени для журнала: 32 бита
/// вместо семи полей. 2024…2100 годы укладываются в диапазон с запасом.
///
/// @param value Момент времени.
/// @return Число секунд; 0, если момент недопустим (0 — это и есть начало
/// отсчёта, поэтому «недопустимо» и «2000-01-01 00:00:00» неразличимы, а оба
/// случая для журнала означают «время неизвестно»).
[[nodiscard]] uint32_t toEpochSeconds(const DateTime& value) noexcept;

/// @brief Восстановить момент времени из секунд от 2000-01-01.
/// @param seconds Секунды от начала отсчёта.
/// @param out Момент времени; при ошибке не изменяется.
/// @return true, если значение удалось разобрать в допустимую дату.
[[nodiscard]] bool fromEpochSeconds(uint32_t seconds, DateTime& out) noexcept;

}  // namespace time
}  // namespace hydro