#include "hydro/pump/pump_cycle.hpp"

namespace hydro {
namespace pump {

PumpCycle::PumpCycle() noexcept
    : _run_seconds(0),
      _pause_minutes(0),
      _phase(PumpPhase::kIdle),
      _phase_started_ms(0),
      _starts_total(0),
      _starts_window(0),
      _starts_today(0),
      _day_stamp(0),
      _last_pause_ms(0),
      _last_run_ms(0),
      _was_allowed(false),
      _held(false),
      _held_at_ms(0),
      _manual_run(false) {}

void PumpCycle::configure(uint16_t run_seconds, uint16_t pause_minutes) noexcept {
  _run_seconds = run_seconds;
  _pause_minutes = pause_minutes;
}

uint32_t PumpCycle::phaseDurationMs() const noexcept {
  if (_phase == PumpPhase::kRunning) {
    return static_cast<uint32_t>(_run_seconds) * 1000u;
  }
  if (_phase == PumpPhase::kPaused) {
    return static_cast<uint32_t>(_pause_minutes) * 60000u;
  }
  return 0;
}

void PumpCycle::startRun(uint32_t now_ms) noexcept {
  _phase = PumpPhase::kRunning;
  _phase_started_ms = now_ms;
  _manual_run = false;
  countStart();
}

bool PumpCycle::startManualRun(uint32_t now_ms) noexcept {
  if (_held || _run_seconds == 0 || _phase == PumpPhase::kRunning) {
    return false;
  }
  if (_phase == PumpPhase::kPaused) {
    _last_pause_ms = static_cast<uint32_t>(now_ms - _phase_started_ms);
  }
  _phase = PumpPhase::kRunning;
  _phase_started_ms = now_ms;
  _manual_run = true;
  countStart();
  return true;
}

bool PumpCycle::stopManualRun(uint32_t now_ms) noexcept {
  if (!_manual_run) {
    return false;
  }
  _last_run_ms = static_cast<uint32_t>(now_ms - _phase_started_ms);
  startPause(now_ms);
  _manual_run = false;
  return true;
}

void PumpCycle::startPause(uint32_t now_ms) noexcept {
  _phase = PumpPhase::kPaused;
  _phase_started_ms = now_ms;
}

void PumpCycle::enterIdle(uint32_t now_ms) noexcept {
  // Если насос работал, его наработка всё равно должна попасть в журнал: пуск
  // был, и время работы оператору нужно.
  if (_phase == PumpPhase::kRunning) {
    _last_run_ms = static_cast<uint32_t>(now_ms - _phase_started_ms);
  }
  _phase = PumpPhase::kIdle;
  _phase_started_ms = now_ms;
  _manual_run = false;
}

void PumpCycle::countStart() noexcept {
  ++_starts_total;
  ++_starts_window;
  ++_starts_today;
}

void PumpCycle::update(uint32_t now_ms, bool allowed, bool hold, uint32_t day_stamp) noexcept {
  // Смена календарного дня сбрасывает суточный счётчик. Недостоверное время
  // (day_stamp == 0) счётчик не трогает: иначе он обнулялся бы каждый проход.
  if (day_stamp != 0 && day_stamp != _day_stamp) {
    _day_stamp = day_stamp;
    _starts_today = 0;
  }

  if (allowed != _was_allowed) {
    // Смена состояния окна: счётчик пусков за окно относится только к нему.
    _starts_window = 0;
    _was_allowed = allowed;
    if (!allowed) {
      // Закрытие окна сбрасывает фазу и при удержании: наработка считается до
      // момента заморозки, иначе в журнал попало бы время, когда насос стоял.
      enterIdle(timerNowMs(now_ms));
    }
  }

  if (!allowed || _run_seconds == 0) {
    if (_phase != PumpPhase::kIdle) {
      enterIdle(timerNowMs(now_ms));
    }
    _held = false;
    return;
  }

  if (hold != _held) {
    if (hold) {
      // Заморозка: таймер фазы фиксируется на этом моменте, насос выключается.
      _held_at_ms = now_ms;
      if (_phase == PumpPhase::kRunning) {
        // Пуск был, поэтому прерванная работа должна попасть в журнал: по
        // записи `pump/off` оператор увидит, сколько насос успел проработать.
        _last_run_ms = static_cast<uint32_t>(now_ms - _phase_started_ms);
      }
      _held = true;
    } else {
      // Продолжение с места остановки: начало фазы сдвигается на длительность
      // удержания, поэтому сбой I²C не съедает выдержанную паузу (инцидент
      // 2026-11-22: 5 секунд потери модулей стоили 3 ч 20 мин паузы).
      _phase_started_ms += static_cast<uint32_t>(now_ms - _held_at_ms);
      if (_phase == PumpPhase::kRunning) {
        // Насос стоял всё удержание: журнал напечатает это как паузу.
        _last_pause_ms = static_cast<uint32_t>(now_ms - _held_at_ms);
      }
      _held = false;
    }
  }

  // Пока удержание активно, фаза и её таймеры не двигаются.
  if (_held) {
    return;
  }

  if (_phase == PumpPhase::kIdle) {
    // Требование заказчика от 2026-11-21: цикл всегда начинается с паузы. Насос
    // не включается ни сразу после прошивки, ни сразу после перезагрузки, ни в
    // первую секунду открытия окна — растениям это не нужно, а человеку рядом с
    // установкой мешает.
    startPause(now_ms);
    return;
  }

  if (static_cast<uint32_t>(now_ms - _phase_started_ms) >= phaseDurationMs()) {
    const uint32_t elapsed = static_cast<uint32_t>(now_ms - _phase_started_ms);
    if (_phase == PumpPhase::kRunning) {
      _last_run_ms = elapsed;
      startPause(now_ms);
      _manual_run = false;
    } else {
      _last_pause_ms = elapsed;
      startRun(now_ms);
    }
  }
}

uint32_t PumpCycle::elapsedMs(uint32_t now_ms) const noexcept {
  if (_phase == PumpPhase::kIdle) {
    return 0;
  }
  const uint32_t elapsed = static_cast<uint32_t>(timerNowMs(now_ms) - _phase_started_ms);
  const uint32_t duration = phaseDurationMs();
  return elapsed >= duration ? duration : elapsed;
}

uint32_t PumpCycle::remainingMs(uint32_t now_ms) const noexcept {
  if (_phase == PumpPhase::kIdle) {
    return 0;
  }
  const uint32_t elapsed = static_cast<uint32_t>(timerNowMs(now_ms) - _phase_started_ms);
  const uint32_t duration = phaseDurationMs();
  return elapsed >= duration ? 0 : duration - elapsed;
}

}  // namespace pump
}  // namespace hydro