#pragma once

#include <cstdint>

namespace hydro {
namespace pump {

/// @brief Фаза цикла полива.
enum class PumpPhase : uint8_t {
  kIdle = 0,     ///< Насос выключен: вне окна, запрещено или не настроен.
  kRunning = 1,  ///< Идёт рабочий интервал.
  kPaused = 2,   ///< Идёт пауза между включениями.
};

/// @brief Неблокирующий цикл «пауза M минут — включён N секунд» (план §3.1).
///
/// @details Никаких `delay()`: цикл продвигается вызовом update() из loop().
/// Правила:
///
/// - **цикл всегда начинается с паузы.** Требование заказчика от 2026-11-21:
///   после прошивки и после перезагрузки насос не должен включаться сразу —
///   растения получают воду только через настроенную паузу. Это же правило
///   действует при открытии окна автополива;
/// - **удержание замораживает цикл, а не сбрасывает его.** Решение заказчика от
///   2026-11-22: сбой I²C с удержанием после восстановления сдвигал паузу на
///   целые сутки (инцидент 09:20:13 — пятисекундная потеря 0x08/0x09 обнулила
///   пауза 8 часов, полив уехал с 14:00 на 17:20). Во время удержания фаза и её
///   таймер стоят, насос выключен; после удержания фаза продолжается с места
///   остановки. Прерванный полив фиксируется в `lastRunMs()`, чтобы журнал
///   показал его честно;
/// - вне разрешённого окна насос выключен, фаза сбрасывается, поэтому после
///   открытия окна снова идёт пауза;
/// - начало и конец фазы сравниваются через `(uint32_t)(now - then)`, что
///   корректно при переполнении `millis()`;
/// - счётчики пусков ведутся отдельно за текущее окно и суммарно (план §3.1.6);
/// - последняя завершённая пауза и последний рабочий интервал сохраняются: их
///   печатает журнал, чтобы по записям было видно, сколько насос ждал и сколько
///   работал.
class PumpCycle {
public:
  PumpCycle() noexcept;

  /// @brief Задать параметры стадии.
  /// @param run_seconds Длительность рабочего интервала, с. 0 — полив отключён.
  /// @param pause_minutes Длительность паузы, мин.
  void configure(uint16_t run_seconds, uint16_t pause_minutes) noexcept;

  /// @brief Продвинуть цикл.
  /// @param now_ms Текущее значение millis().
  /// @param allowed Разрешён ли полив сейчас (окно открыто и нет запретов).
  /// @param hold Удержание (после старта или аварии): таймер фазы заморожен,
  /// насос выключен. Окно при этом обрабатывается как обычно.
  /// @param day_stamp Календарный день местного времени: `год*10000+месяц*100+день`.
  /// Смена значения сбрасывает счётчик пусков за сутки. 0 — время недостоверно,
  /// суточный счётчик при этом не сбрасывается.
  void update(uint32_t now_ms, bool allowed, bool hold, uint32_t day_stamp) noexcept;

  /// @brief Немедленно начать разовую рабочую фазу по длительности текущей стадии.
  /// @param now_ms Текущее значение millis().
  /// @return false, если насос уже работает, цикл удерживается или интервал равен 0.
  bool startManualRun(uint32_t now_ms) noexcept;

  /// @brief Завершить только разовую рабочую фазу и начать новую паузу стадии.
  /// @param now_ms Текущее значение millis().
  /// @return false, если разовый полив сейчас не выполняется.
  bool stopManualRun(uint32_t now_ms) noexcept;

  /// @brief Насос должен работать. Во время удержания — всегда ложь.
  [[nodiscard]] bool isOn() const noexcept { return !_held && _phase == PumpPhase::kRunning; }

  /// @brief Выполняется ли именно разовый запуск из сервисной страницы.
  [[nodiscard]] bool isManualRun() const noexcept { return _manual_run; }

  /// @brief Текущая фаза. Прерванный удержанием полив показывается как пауза:
  /// насос физически остановлен, а монитор рядом показывает строку «Удержание».
  [[nodiscard]] PumpPhase phase() const noexcept {
    if (_held && _phase == PumpPhase::kRunning) {
      return PumpPhase::kPaused;
    }
    return _phase;
  }

  /// @brief Остаток текущей фазы, мс. 0 — фаза не идёт.
  [[nodiscard]] uint32_t remainingMs(uint32_t now_ms) const noexcept;

  /// @brief Сколько текущая фаза уже длится, мс. 0 — фаза не идёт.
  [[nodiscard]] uint32_t elapsedMs(uint32_t now_ms) const noexcept;

  /// @brief Полная длительность текущей фазы, мс. 0 — фаза не идёт.
  [[nodiscard]] uint32_t phaseDurationMs() const noexcept;

  /// @brief Настроенная длительность работы насоса, с.
  [[nodiscard]] uint16_t runSeconds() const noexcept { return _run_seconds; }

  /// @brief Настроенная длительность паузы, мин.
  [[nodiscard]] uint16_t pauseMinutes() const noexcept { return _pause_minutes; }

  /// @brief Пусков всего с момента старта контроллера.
  [[nodiscard]] uint32_t startsTotal() const noexcept { return _starts_total; }

  /// @brief Пусков в текущем окне.
  [[nodiscard]] uint32_t startsInWindow() const noexcept { return _starts_window; }

  /// @brief Пусков за текущие сутки по местному времени.
  [[nodiscard]] uint32_t startsToday() const noexcept { return _starts_today; }

  /// @brief Сколько длилась последняя завершённая пауза, мс.
  ///
  /// @details Это фактическое время, а не настройка: пауза может быть прервана
  /// закрытием окна. Журнал печатает его перед пуском.
  [[nodiscard]] uint32_t lastPauseMs() const noexcept { return _last_pause_ms; }

  /// @brief Сколько длился последний рабочий интервал, мс.
  [[nodiscard]] uint32_t lastRunMs() const noexcept { return _last_run_ms; }

private:
  /// @brief Момент, на котором стоят фаза и её таймеры: при удержании — момент
  /// заморозки, иначе — текущее время.
  ///
  /// @details Отсюда же считается наработка, если окно закрылось во время
  /// удержания: в журнал не должно попасть время, когда насос стоял.
  [[nodiscard]] uint32_t timerNowMs(uint32_t now_ms) const noexcept {
    return _held ? _held_at_ms : now_ms;
  }

  void startRun(uint32_t now_ms) noexcept;
  void startPause(uint32_t now_ms) noexcept;
  void enterIdle(uint32_t now_ms) noexcept;
  void countStart() noexcept;

  uint16_t _run_seconds;
  uint16_t _pause_minutes;
  PumpPhase _phase;
  uint32_t _phase_started_ms;
  uint32_t _starts_total;
  uint32_t _starts_window;
  uint32_t _starts_today;
  uint32_t _day_stamp;
  uint32_t _last_pause_ms;
  uint32_t _last_run_ms;
  bool _was_allowed;
  bool _held;            ///< Цикл заморожен удержанием.
  uint32_t _held_at_ms;  ///< Момент начала заморозки; таймеры стоят на нём.
  bool _manual_run;      ///< Рабочая фаза начата вручную из сервисной страницы.
};

}  // namespace pump
}  // namespace hydro