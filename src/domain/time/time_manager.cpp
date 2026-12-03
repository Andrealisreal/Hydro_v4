#include "hydro/time/time_manager.hpp"

namespace hydro {
namespace time {

TimeManager::TimeManager(ClockSource* source) noexcept
    : _source(source),
      _current{0, 0, 0, 0, 0, 0},
      _reliable(false),
      _last_status(TimeStatus::kNoSource),
      _fail_streak(0),
      _reference_count(0),
      _rtc_write_failures(0),
      _utc_offset_minutes(0),
      _rtc_value{0, 0, 0, 0, 0, 0},
      _has_rtc_value(false),
      _reference_value{0, 0, 0, 0, 0, 0},
      _has_reference(false),
      _reference_delta_s(0),
      _current_delta_s(0),
      _suspect(false),
      _suspect_since_ms(0),
      _network_fallback(false),
      _network_fallback_since_ms(0),
      _advance_ms(0),
      _advance_valid(false) {}

void TimeManager::setSource(ClockSource* source) noexcept {
  _source = source;
}

void TimeManager::registerFailure(uint32_t now_ms) noexcept {
  if (_fail_streak < 255) {
    ++_fail_streak;
  }

  // Держаться не за что: до первого достоверного чтения времени нет вовсе.
  if (!isValid(_current)) {
    _reliable = false;
    _suspect = false;
    _network_fallback = false;
    return;
  }

  // Первый отказ запускает карантин. Время продолжает идти по millis(), и
  // автоматика работает штатно: одиночный отказ RTC не должен сбрасывать
  // расписания и текущую фазу полива.
  if (!_suspect) {
    _suspect = true;
    _suspect_since_ms = now_ms;
    _network_fallback = false;
  }

  const uint32_t suspect_elapsed = static_cast<uint32_t>(now_ms - _suspect_since_ms);
  if (!_network_fallback && suspect_elapsed >= kClockGraceMs) {
    // Карантин закончился: даём сети отдельное окно, равное карантину.
    _network_fallback = true;
    _network_fallback_since_ms = now_ms;
  }

  if (_network_fallback) {
    // Переход не должен сбросить расписание в тот же проход, когда NTP ещё
    // только запрошен. Текущее время продолжает идти по millis() до первого
    // сетевого эталона или до окончания резервного окна.
    _reliable = static_cast<uint32_t>(now_ms - _network_fallback_since_ms) < kNetworkFallbackMs;
  } else {
    // До перехода на NTP время продолжает идти по millis().
    _reliable = true;
  }
}

void TimeManager::advanceTo(uint32_t now_ms) noexcept {
  if (!_advance_valid) {
    // Якорь неизвестен (только что применён эталон): просто запоминаем момент.
    _advance_ms = now_ms;
    _advance_valid = true;
    return;
  }
  if (!isValid(_current)) {
    _advance_ms = now_ms;
    return;
  }
  const uint32_t elapsed = static_cast<uint32_t>(now_ms - _advance_ms);
  const uint32_t seconds = elapsed / 1000u;
  if (seconds == 0) {
    return;
  }
  _current = addSeconds(_current, static_cast<int32_t>(seconds));
  _advance_ms += seconds * 1000u;
}

uint32_t TimeManager::graceRemainingMs(uint32_t now_ms) const noexcept {
  if (!_suspect || !isValid(_current)) {
    return 0;
  }
  if (_network_fallback) {
    return networkFallbackRemainingMs(now_ms);
  }
  const uint32_t elapsed = static_cast<uint32_t>(now_ms - _suspect_since_ms);
  return elapsed >= kClockGraceMs ? 0 : kClockGraceMs - elapsed;
}

uint32_t TimeManager::networkFallbackRemainingMs(uint32_t now_ms) const noexcept {
  if (!_network_fallback || !isValid(_current)) {
    return 0;
  }
  const uint32_t elapsed = static_cast<uint32_t>(now_ms - _network_fallback_since_ms);
  return elapsed >= kNetworkFallbackMs ? 0 : kNetworkFallbackMs - elapsed;
}

TimeStatus TimeManager::refresh(uint32_t now_ms) noexcept {
  // Сначала часы идут по millis(): даже если источник молчит, время не должно
  // застывать — иначе расписания работают по неподвижному моменту.
  advanceTo(now_ms);

  if (_source == nullptr) {
    _reliable = false;
    _suspect = false;
    _network_fallback = false;
    _last_status = TimeStatus::kNoSource;
    return _last_status;
  }

  DateTime value = _current;
  if (!_source->read(value)) {
    _last_status = TimeStatus::kReadFailed;
    registerFailure(now_ms);
    return _last_status;
  }

  // Одиночный сбой чтения DS1307 даёт правдоподобный по шине, но бессмысленный
  // набор полей (месяц 165). Перечитываем один раз, прежде чем объявлять время
  // недостоверным: иначе автополив и вентиляторы дёргаются на каждом сбое.
  // Севшая батарея даст 2000-01-01 и на втором чтении — тогда недостоверность
  // настоящая.
  if (!isValid(value)) {
    DateTime retry = value;
    if (_source->read(retry) && isValid(retry)) {
      value = retry;
    }
  }

  // Сырое чтение сохраняется как есть: оператору важно видеть, что именно
  // отдают часы, даже если значение вне допустимого диапазона.
  _rtc_value = value;
  _has_rtc_value = true;

  if (!isValid(value)) {
    // DS1307 с севшей батареей отдаёт 2000-01-01: это недостоверное время,
    // а не повод считать установку исправной (план §3.7.4).
    _last_status = TimeStatus::kInvalidTime;
    registerFailure(now_ms);
    return _last_status;
  }

  // Скачок между двумя чтениями — это не ход часов, а мусор с шины. Правдоподобная
  // по полям, но неверная дата (2026-04-21 вместо 2026-11-21) не должна перебивать
  // уже принятое время: иначе уезжают все отметки в журнале и вычисление стадии.
  if (isValid(_current)) {
    // Measure the fresh RTC reading against the expected current moment before
    // accepting it. This excludes time elapsed since the last NTP reference.
    const int32_t step = secondsBetween(_current, value);
    if (_has_reference) {
      _current_delta_s = step;
    }
    if (step > kMaxClockStepSeconds || step < -kMaxClockStepSeconds) {
      _last_status = TimeStatus::kInvalidTime;
      registerFailure(now_ms);
      return _last_status;
    }
  }

  // Удачное чтение RTC снимает и карантин, и сетевой фолбэк: следующий сбой
  // начинает полный новый цикл проверки источника.
  _fail_streak = 0;
  _suspect = false;
  _network_fallback = false;
  _current = value;
  _advance_ms = now_ms;
  _advance_valid = true;
  _reliable = true;
  _last_status = TimeStatus::kOk;
  return _last_status;
}

TimeStatus TimeManager::applyReference(const DateTime& value) noexcept {
  return applyReferenceInternal(value, false, 0);
}

TimeStatus TimeManager::applyNetworkReference(const DateTime& value, uint32_t now_ms) noexcept {
  return applyReferenceInternal(value, true, now_ms);
}

TimeStatus TimeManager::applyReferenceInternal(const DateTime& value, bool keep_network_fallback,
                                               uint32_t now_ms) noexcept {
  if (!isValid(value)) {
    // Неверное эталонное время не применяется и не портит текущее.
    _last_status = TimeStatus::kInvalidTime;
    return _last_status;
  }

  // Расхождение сети и RTC считается до записи: после неё часы уже равны эталону.
  _reference_value = value;
  _has_reference = true;
  if (_has_rtc_value && isValid(_rtc_value)) {
    const int32_t day_delta = daysBetween(_rtc_value, value);
    const int32_t rtc_seconds = static_cast<int32_t>(_rtc_value.hour) * 3600 +
                                static_cast<int32_t>(_rtc_value.minute) * 60 + _rtc_value.second;
    const int32_t net_seconds = static_cast<int32_t>(value.hour) * 3600 +
                                static_cast<int32_t>(value.minute) * 60 + value.second;
    _reference_delta_s = day_delta * 86400 + (net_seconds - rtc_seconds);
  } else {
    _reference_delta_s = 0;
  }

  _current = value;
  _current_delta_s = 0;  // RTC is expected to equal the newly applied reference.
  if (keep_network_fallback) {
    _advance_ms = now_ms;
    _advance_valid = true;
  } else {
    _advance_valid = false;  // The next refresh() establishes the millis() anchor.
  }
  _fail_streak = 0;
  ++_reference_count;

  if (keep_network_fallback && _suspect) {
    // Сетевая синхронизация поддерживает расписания, но не доказывает, что RTC
    // восстановился. Только успешное чтение самого RTC снимает suspect.
    if (!_network_fallback && static_cast<uint32_t>(now_ms - _suspect_since_ms) >= kClockGraceMs) {
      _network_fallback = true;
      _network_fallback_since_ms = now_ms;
    }
    // Каждый свежий NTP-эталон даёт полный новый резервный интервал, в том
    // числе если предыдущий интервал уже истёк к моменту ответа.
    if (_network_fallback) {
      _network_fallback_since_ms = now_ms;
    }
    _reliable = true;
  } else {
    _suspect = false;
    _network_fallback = false;
    _reliable = true;
  }
  return store(value);
}

TimeStatus TimeManager::setManual(const DateTime& value) noexcept {
  return applyReference(value);
}

DateTime TimeManager::localTime() const noexcept {
  return addMinutes(_current, _utc_offset_minutes);
}

TimeStatus TimeManager::store(const DateTime& value) noexcept {
  if (_source == nullptr) {
    _last_status = TimeStatus::kNoSource;
    return _last_status;
  }
  if (!_source->write(value)) {
    // Время в памяти верно, но после перезапуска его придётся получать снова.
    ++_rtc_write_failures;
    _last_status = TimeStatus::kRtcWriteFailed;
    return _last_status;
  }
  _last_status = TimeStatus::kOk;
  return _last_status;
}

}  // namespace time
}  // namespace hydro