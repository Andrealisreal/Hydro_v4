#include "hydro/time/date_time.hpp"

namespace hydro {
namespace time {
namespace {

/// @brief Смещение начала месяца для алгоритма дня недели.
constexpr uint8_t kWeekdayTable[12] = {0, 3, 2, 5, 0, 3, 5, 1, 4, 6, 2, 4};

/// @brief Сутки от 2000-01-01 00:00:00 (для представления времени журнала).
constexpr int32_t kEpochDay2000 = 10957;

/// @brief Число суток от 1970-01-01 для даты (алгоритм «days from civil»).
///
/// @details Без циклов и таблиц: работает для любого года, поэтому одинаково
/// годится и для расчёта интервалов, и для перевода времени журнала.
int32_t daysFromCivil(int32_t year, uint32_t month, uint32_t day) noexcept {
  year -= month <= 2u ? 1 : 0;
  const int32_t era = (year >= 0 ? year : year - 399) / 400;
  const uint32_t year_of_era = static_cast<uint32_t>(year - era * 400);
  const uint32_t day_of_year = (153u * (month > 2u ? month - 3u : month + 9u) + 2u) / 5u + day - 1u;
  const uint32_t day_of_era =
      year_of_era * 365u + year_of_era / 4u - year_of_era / 100u + day_of_year;
  return era * 146097 + static_cast<int32_t>(day_of_era) - 719468;
}

/// @brief Обратный перевод: дата по числу суток от 1970-01-01.
void civilFromDays(int32_t days, int32_t& year, uint32_t& month, uint32_t& day) noexcept {
  days += 719468;
  const int32_t era = (days >= 0 ? days : days - 146096) / 146097;
  const uint32_t day_of_era = static_cast<uint32_t>(days - era * 146097);
  const uint32_t year_of_era =
      (day_of_era - day_of_era / 1460u + day_of_era / 36524u - day_of_era / 146096u) / 365u;
  const int32_t year_of_era_full = static_cast<int32_t>(year_of_era) + era * 400;
  const uint32_t day_of_year =
      day_of_era - (365u * year_of_era + year_of_era / 4u - year_of_era / 100u);
  const uint32_t month_prime = (5u * day_of_year + 2u) / 153u;
  day = day_of_year - (153u * month_prime + 2u) / 5u + 1u;
  month = month_prime < 10u ? month_prime + 3u : month_prime - 9u;
  year = year_of_era_full + (month <= 2u ? 1 : 0);
}

}  // namespace

bool isLeapYear(uint16_t year) noexcept {
  return (year % 4u == 0u && year % 100u != 0u) || (year % 400u == 0u);
}

uint8_t daysInMonth(uint16_t year, uint8_t month) noexcept {
  switch (month) {
    case 1:
    case 3:
    case 5:
    case 7:
    case 8:
    case 10:
    case 12:
      return 31;
    case 4:
    case 6:
    case 9:
    case 11:
      return 30;
    case 2:
      return isLeapYear(year) ? 29 : 28;
    default:
      return 0;
  }
}

bool isValid(const DateTime& value) noexcept {
  if (value.year < kMinValidYear || value.year > kMaxValidYear) {
    return false;
  }
  if (value.month < 1 || value.month > 12) {
    return false;
  }
  if (value.day < 1 || value.day > daysInMonth(value.year, value.month)) {
    return false;
  }
  return value.hour <= 23 && value.minute <= 59 && value.second <= 59;
}

uint8_t weekdayIso(const DateTime& value) noexcept {
  if (!isValid(value)) {
    return 0;
  }
  // Алгоритм Сакамото: результат 0 — воскресенье.
  uint16_t year = value.year;
  if (value.month < 3) {
    --year;
  }
  const uint32_t sum = static_cast<uint32_t>(year) + year / 4u - year / 100u + year / 400u +
                       kWeekdayTable[value.month - 1] + value.day;
  const uint8_t sunday_based = static_cast<uint8_t>(sum % 7u);
  return (sunday_based == 0) ? 7 : sunday_based;
}

int compare(const DateTime& lhs, const DateTime& rhs) noexcept {
  if (lhs.year != rhs.year) {
    return (lhs.year < rhs.year) ? -1 : 1;
  }
  if (lhs.month != rhs.month) {
    return (lhs.month < rhs.month) ? -1 : 1;
  }
  if (lhs.day != rhs.day) {
    return (lhs.day < rhs.day) ? -1 : 1;
  }
  if (lhs.hour != rhs.hour) {
    return (lhs.hour < rhs.hour) ? -1 : 1;
  }
  if (lhs.minute != rhs.minute) {
    return (lhs.minute < rhs.minute) ? -1 : 1;
  }
  if (lhs.second != rhs.second) {
    return (lhs.second < rhs.second) ? -1 : 1;
  }
  return 0;
}

DateTime addMinutes(const DateTime& value, int32_t minutes) noexcept {
  if (!isValid(value)) {
    return value;
  }

  DateTime result = value;

  // Сначала нормализуем часы и минуты, затем разносим перенос по датам.
  int32_t total_minutes = static_cast<int32_t>(result.hour) * 60 + result.minute + minutes;
  int32_t day_shift = 0;
  while (total_minutes < 0) {
    total_minutes += 24 * 60;
    --day_shift;
  }
  while (total_minutes >= 24 * 60) {
    total_minutes -= 24 * 60;
    ++day_shift;
  }
  result.hour = static_cast<uint8_t>(total_minutes / 60);
  result.minute = static_cast<uint8_t>(total_minutes % 60);

  int32_t day = static_cast<int32_t>(result.day) + day_shift;
  while (day < 1) {
    if (result.month == 1) {
      result.month = 12;
      --result.year;
    } else {
      --result.month;
    }
    day += daysInMonth(result.year, result.month);
  }
  while (day > daysInMonth(result.year, result.month)) {
    day -= daysInMonth(result.year, result.month);
    if (result.month == 12) {
      result.month = 1;
      ++result.year;
    } else {
      ++result.month;
    }
  }
  result.day = static_cast<uint8_t>(day);

  return result;
}

namespace {

/// @brief Деление с округлением вниз (для отрицательных лет).
int32_t floorDiv(int32_t value, int32_t divisor) noexcept {
  const int32_t quotient = value / divisor;
  if (value % divisor != 0 && ((value < 0) != (divisor < 0))) {
    return quotient - 1;
  }
  return quotient;
}

/// @brief Номер суток от 1970-01-01 по пролептическому григорианскому календарю.
int32_t daysFromCivil(int32_t year, uint8_t month, uint8_t day) noexcept {
  const int32_t y = year - (month <= 2 ? 1 : 0);
  const int32_t era = floorDiv(y, 400);
  const uint32_t year_of_era = static_cast<uint32_t>(y - era * 400);
  const uint32_t day_of_year =
      (153u * static_cast<uint32_t>(month + (month > 2 ? -3 : 9)) + 2u) / 5u + day - 1u;
  const uint32_t day_of_era =
      year_of_era * 365u + year_of_era / 4u - year_of_era / 100u + day_of_year;
  return era * 146097 + static_cast<int32_t>(day_of_era) - 719468;
}

}  // namespace

int32_t daysBetween(const DateTime& from, const DateTime& to) noexcept {
  if (!isValid(from) || !isValid(to)) {
    return 0;
  }
  return daysFromCivil(to.year, to.month, to.day) - daysFromCivil(from.year, from.month, from.day);
}

uint32_t toEpochSeconds(const DateTime& value) noexcept {
  if (!isValid(value)) {
    return 0;
  }
  const int32_t days =
      daysFromCivil(static_cast<int32_t>(value.year), value.month, value.day) - kEpochDay2000;
  if (days < 0) {
    return 0;
  }
  const uint32_t seconds = static_cast<uint32_t>(days) * 86400u +
                           static_cast<uint32_t>(value.hour) * 3600u +
                           static_cast<uint32_t>(value.minute) * 60u + value.second;
  return seconds;
}

DateTime addSeconds(const DateTime& value, int32_t seconds) noexcept {
  if (!isValid(value)) {
    return value;
  }

  // Секунды раскладываются на целые минуты и остаток: так переносы через
  // границы минут, часов и суток делает addMinutes().
  int32_t minutes = seconds / 60;
  int32_t rest = seconds % 60;
  if (rest < 0) {
    rest += 60;
    --minutes;
  }

  DateTime result = addMinutes(value, minutes);
  if (!isValid(result)) {
    return value;
  }
  const int32_t total_seconds = static_cast<int32_t>(result.second) + rest;
  if (total_seconds >= 60) {
    result = addMinutes(result, 1);
    if (!isValid(result)) {
      return value;
    }
    result.second = static_cast<uint8_t>(total_seconds - 60);
  } else {
    result.second = static_cast<uint8_t>(total_seconds);
  }
  return result;
}

int32_t secondsBetween(const DateTime& from, const DateTime& to) noexcept {
  if (!isValid(from) || !isValid(to)) {
    return 0;
  }
  const int32_t days = daysFromCivil(static_cast<int32_t>(to.year), to.month, to.day) -
                       daysFromCivil(static_cast<int32_t>(from.year), from.month, from.day);
  const int32_t to_seconds = static_cast<int32_t>(to.hour) * 3600 + to.minute * 60 + to.second;
  const int32_t from_seconds =
      static_cast<int32_t>(from.hour) * 3600 + from.minute * 60 + from.second;
  return days * 86400 + (to_seconds - from_seconds);
}

bool fromEpochSeconds(uint32_t seconds, DateTime& out) noexcept {
  const uint32_t days = seconds / 86400u;
  const uint32_t rest = seconds % 86400u;
  int32_t year = 0;
  uint32_t month = 0;
  uint32_t day = 0;
  civilFromDays(static_cast<int32_t>(days) + kEpochDay2000, year, month, day);
  if (year < 0 || year > 9999 || month < 1 || month > 12 || day < 1 || day > 31) {
    return false;
  }

  DateTime result;
  result.year = static_cast<uint16_t>(year);
  result.month = static_cast<uint8_t>(month);
  result.day = static_cast<uint8_t>(day);
  result.hour = static_cast<uint8_t>(rest / 3600u);
  result.minute = static_cast<uint8_t>((rest % 3600u) / 60u);
  result.second = static_cast<uint8_t>(rest % 60u);
  if (!isValid(result)) {
    return false;
  }
  out = result;
  return true;
}

}  // namespace time
}  // namespace hydro