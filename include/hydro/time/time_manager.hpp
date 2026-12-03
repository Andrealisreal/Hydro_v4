#pragma once

#include <cstdint>

#include "hydro/time/clock_source.hpp"
#include "hydro/time/date_time.hpp"

namespace hydro {
namespace time {

/// @brief Исход обращения к источнику времени.
enum class TimeStatus : uint8_t {
  kOk = 0,          ///< Время получено и достоверно.
  kNoSource,        ///< Источник не подключён.
  kReadFailed,      ///< Источник не отвечает.
  kInvalidTime,     ///< Значение вне допустимых пределов.
  kRtcWriteFailed,  ///< Время принято, но в RTC не записано.
};

/// @brief Сколько часы могут молчать до перехода на резерв NTP.
///
/// @details На недостоверном времени завязана половина поведения (полив, свет,
/// вентиляторы, стадия), поэтому одиночный отказ RTC не должен выключать установку.
/// Первые 30 минут время продолжает идти по `millis()` без смены источника.
constexpr uint32_t kClockGraceMs = 30u * 60u * 1000u;

/// @brief Сколько работать по NTP после истечения карантина RTC.
///
/// @details Значение намеренно равно карантину: за это время сеть должна либо
/// вернуть эталон времени, либо установка безопасно остановит расписания.
constexpr uint32_t kNetworkFallbackMs = kClockGraceMs;

/// @brief Максимальный шаг часов между двумя чтениями, секунды.
///
/// @details DS1307 с севшей батареей отдаёт правдоподобные, но неверные даты
/// (на плате видели 2026-04-21 вместо 2026-11-21). Между двумя опросами часы не
/// могут прыгнуть на месяцы, поэтому такое чтение не принимается: иначе одна
/// мусорная дата перебивала только что полученное время NTP, и все отметки в
/// журнале уезжали вместе с ней.
constexpr int32_t kMaxClockStepSeconds = 300;

/// @brief Владелец достоверного времени установки.
///
/// @details Инварианты (план §3.7):
/// 1. Достоверным считается только время в диапазоне годов
///    kMinValidYear…kMaxValidYear с корректной календарной датой.
/// 2. Пока нет ни подтверждённого RTC, ни действующего NTP-фолбэка,
///    автоматический полив запрещён — признак отдаётся через isReliable().
/// 3. Эталонное время (NTP или ручной ввод) применяется только после проверки
///    и сразу записывается в RTC, чтобы пережить перезапуск.
/// 4. Отказ записи в RTC не делает уже принятое время недостоверным, но
///    считается и отдаётся наружу.
class TimeManager {
public:
  /// @brief Создать менеджер.
  /// @param source Источник времени; nullptr означает «нет RTC».
  explicit TimeManager(ClockSource* source = nullptr) noexcept;

  /// @brief Заменить источник времени (например, после инициализации шины).
  void setSource(ClockSource* source) noexcept;

  /// @brief Прочитать время из источника и обновить признак достоверности.
  ///
  /// @details Перед чтением часы продолжаются по `millis()`: между опросами время
  /// должно идти, иначе при отказе RTC оно застывает и расписания работают по
  /// неподвижному моменту.
  ///
  /// @param now_ms Текущее значение millis().
  /// @return Исход чтения.
  TimeStatus refresh(uint32_t now_ms) noexcept;

  /// @brief Принять эталонное время вручную и записать его в источник.
  /// @param value Проверяемое значение.
  /// @return Исход применения.
  TimeStatus applyReference(const DateTime& value) noexcept;

  /// @brief Принять сетевой эталон и продлить резервное окно NTP.
  /// @param value Проверяемое время UTC.
  /// @param now_ms Текущее значение millis().
  /// @return Исход применения.
  TimeStatus applyNetworkReference(const DateTime& value, uint32_t now_ms) noexcept;

  /// @brief Установить время вручную (страница настроек, этап P10).
  /// @param value Проверяемое значение.
  /// @return Исход применения.
  TimeStatus setManual(const DateTime& value) noexcept;

  /// @brief Время достоверно; автоматика может опираться на расписания.
  [[nodiscard]] bool isReliable() const noexcept { return _reliable; }

  /// @brief Часы под подозрением: чтение не удалось, действует резерв.
  ///
  /// @details Во время карантина и NTP-фолбэка `isReliable()` остаётся `true`:
  /// время продолжает идти по `millis()`, а расписания не сбрасывают фазы.
  [[nodiscard]] bool isSuspect() const noexcept { return _suspect; }

  /// @brief Работа по NTP после истечения карантина RTC.
  [[nodiscard]] bool isNetworkFallback() const noexcept { return _network_fallback && _reliable; }

  /// @brief Остаток текущего окна до остановки расписаний, мс.
  /// @param now_ms Текущее значение millis().
  [[nodiscard]] uint32_t graceRemainingMs(uint32_t now_ms) const noexcept;

  /// @brief Остаток окна NTP-фолбэка, мс.
  /// @param now_ms Текущее значение millis().
  [[nodiscard]] uint32_t networkFallbackRemainingMs(uint32_t now_ms) const noexcept;

  /// @brief Текущий момент времени (UTC либо местный — см. utcOffsetMinutes).
  [[nodiscard]] const DateTime& current() const noexcept { return _current; }

  /// @brief Исход последнего обращения.
  [[nodiscard]] TimeStatus lastStatus() const noexcept { return _last_status; }

  /// @brief Сколько раз применялось эталонное время.
  [[nodiscard]] uint32_t referenceCount() const noexcept { return _reference_count; }

  /// @brief Сколько раз не удалось записать время в RTC.
  [[nodiscard]] uint32_t rtcWriteFailureCount() const noexcept { return _rtc_write_failures; }

  /// @brief Последнее значение, прочитанное из источника времени.
  [[nodiscard]] const DateTime& rtcValue() const noexcept { return _rtc_value; }

  /// @brief Источник хоть раз отдал значение (даже недостоверное).
  [[nodiscard]] bool hasRtcValue() const noexcept { return _has_rtc_value; }

  /// @brief Последнее эталонное время, принятое по сети (NTP).
  [[nodiscard]] const DateTime& referenceValue() const noexcept { return _reference_value; }

  /// @brief Эталонное время уже применялось хотя бы раз.
  [[nodiscard]] bool hasReference() const noexcept { return _has_reference; }

  /// @brief Network minus RTC at the last reference, in seconds.
  ///
  /// @details This is the historical correction, not the current drift. It does
  /// not change until the next reference is applied.
  [[nodiscard]] int32_t referenceDeltaSeconds() const noexcept { return _reference_delta_s; }

  /// @brief Deviation of the latest RTC reading from the expected current time.
  ///
  /// @details Measured before accepting the fresh RTC reading, so time elapsed
  /// after NTP is not mistaken for clock drift. Zero means that RTC kept pace
  /// with the manager.
  [[nodiscard]] int32_t currentDeltaSeconds() const noexcept { return _current_delta_s; }

  /// @brief Смещение местного времени от UTC, минуты.
  void setUtcOffsetMinutes(int16_t minutes) noexcept { _utc_offset_minutes = minutes; }

  /// @brief Смещение местного времени от UTC, минуты.
  [[nodiscard]] int16_t utcOffsetMinutes() const noexcept { return _utc_offset_minutes; }

  /// @brief Местное время: current() плюс смещение пояса.
  [[nodiscard]] DateTime localTime() const noexcept;

private:
  /// @brief Применить проверенное значение и записать его в источник.
  TimeStatus applyReferenceInternal(const DateTime& value, bool keep_network_fallback,
                                    uint32_t now_ms) noexcept;

  /// @brief Записать принятое время в источник.
  TimeStatus store(const DateTime& value) noexcept;

  /// @brief Учесть неудачное чтение: карантин, затем недостоверность.
  /// @param now_ms Текущее значение millis().
  void registerFailure(uint32_t now_ms) noexcept;

  /// @brief Продолжить часы по millis() до момента now_ms.
  /// @param now_ms Текущее значение millis().
  void advanceTo(uint32_t now_ms) noexcept;

  ClockSource* _source;
  DateTime _current;
  bool _reliable;
  TimeStatus _last_status;
  uint8_t _fail_streak;  ///< Сколько подряд чтений не удались.
  uint32_t _reference_count;
  uint32_t _rtc_write_failures;
  int16_t _utc_offset_minutes;
  DateTime _rtc_value;         ///< Последнее чтение источника (как есть).
  bool _has_rtc_value;         ///< Источник хоть раз ответил.
  DateTime _reference_value;   ///< Последнее эталонное (сетевое) время.
  bool _has_reference;         ///< Эталон применялся хотя бы раз.
  int32_t _reference_delta_s;  ///< Сеть минус RTC в момент сверки, с.
  int32_t _current_delta_s;    ///< Последнее RTC минус ожидаемое время, с.

  bool _suspect;                        ///< RTC не подтверждён, время удерживается.
  uint32_t _suspect_since_ms;           ///< Начало карантина RTC, millis().
  bool _network_fallback;               ///< Расписания поддерживаются резервом NTP.
  uint32_t _network_fallback_since_ms;  ///< Начало текущего окна NTP.
  uint32_t _advance_ms;                 ///< Момент millis(), к которому привязано _current.
  bool _advance_valid;                  ///< Привязка известна; иначе следующий refresh её задаст.
};

}  // namespace time
}  // namespace hydro