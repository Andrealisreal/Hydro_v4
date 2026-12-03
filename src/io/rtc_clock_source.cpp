#include "hydro/io/rtc_clock_source.hpp"

#include <Wire.h>

#include "hydro/time/date_time.hpp"

namespace hydro {
namespace io {
namespace {

/// @brief Адрес DS1307 на шине I²C.
constexpr uint8_t kRtcAddress = 0x68;

/// @brief Регистр секунд: бит 7 — бит остановки генератора.
constexpr uint8_t kRegisterSeconds = 0x00;

/// @brief Перевести число 0…99 в двоично-десятичный код.
uint8_t toBcd(uint8_t value) noexcept {
  return static_cast<uint8_t>(((value / 10u) << 4) | (value % 10u));
}

}  // namespace

RtcClockSource::RtcClockSource() noexcept : _rtc(), _present(false) {}

bool RtcClockSource::probe() {
  Wire.beginTransmission(kRtcAddress);
  return Wire.endTransmission() == 0;
}

bool RtcClockSource::begin() {
  _rtc.begin();
  _present = probe();
  return _present;
}

bool RtcClockSource::read(time::DateTime& out) {
  if (!probe()) {
    _present = false;
    return false;
  }
  _present = true;

  _rtc.read();
  time::DateTime value = {};
  value.year = _rtc.getYear();
  value.month = _rtc.getMonth();
  value.day = _rtc.getDay();
  value.hour = _rtc.getHour();
  value.minute = _rtc.getMinute();
  value.second = _rtc.getSecond();
  out = value;
  return true;
}

bool RtcClockSource::write(const time::DateTime& value) {
  if (!time::isValid(value)) {
    return false;
  }
  if (!probe()) {
    _present = false;
    return false;
  }
  _present = true;

  // Запись выполняется напрямую по регистрам DS1307: метод RTC::set()
  // объявляет год как uint8_t, но вычитает из него 2000, поэтому сохранить
  // 2026 и далее через него нельзя. Библиотека остаётся для чтения.
  //
  // Порядок регистров: секунды, минуты, часы, день недели, дата, месяц, год.
  Wire.beginTransmission(kRtcAddress);
  Wire.write(kRegisterSeconds);
  Wire.write(toBcd(value.second));  // бит 7 = 0: генератор запущен
  Wire.write(toBcd(value.minute));
  Wire.write(toBcd(value.hour));               // 24-часовой режим
  Wire.write(toBcd(time::weekdayIso(value)));  // 1 — понедельник
  Wire.write(toBcd(value.day));
  Wire.write(toBcd(value.month));
  Wire.write(toBcd(static_cast<uint8_t>(value.year % 100u)));
  if (Wire.endTransmission() != 0) {
    return false;
  }

  // Подтверждение чтением: ошибки шины иначе остались бы незамеченными.
  _rtc.read();
  return _rtc.getYear() == value.year && _rtc.getMonth() == value.month &&
         _rtc.getDay() == value.day && _rtc.getHour() == value.hour &&
         _rtc.getMinute() == value.minute;
}

}  // namespace io
}  // namespace hydro