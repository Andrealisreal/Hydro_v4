#include "hydro/automation/automation.hpp"

#include "hydro/light/light_logic.hpp"

namespace hydro {
namespace automation {

namespace {

/// @brief Перевести время суток из настроек в суточное окно.
time::DailyWindow toWindow(const settings::TimeOfDay& start,
                           const settings::TimeOfDay& end) noexcept {
  time::DailyWindow window;
  window.start_minute = time::minuteOfDay(start.hour, start.minute);
  window.end_minute = time::minuteOfDay(end.hour, end.minute);
  return window;
}

}  // namespace

Automation::Automation(const settings::Settings& settings) noexcept
    : _settings(settings),
      _stage_config(),
      _light_window(),
      _water_window(),
      _night_window(),
      _pump(),
      _heater(),
      _fans(),
      _stage(),
      _demand(relays::safeDemand()),
      _last_light(relays::LoadState::kOff),
      _hold_until_ms(kHoldOffMs),
      _status() {
  _status.stage = 0;
  _status.day_number = 0;
  _status.calendar_used = false;
  _status.calendar_valid = false;
  _status.window_open = false;
  _status.night = false;
  _status.light_on = false;
  _status.heater_on = false;
  _status.fans_on = false;
  _status.pump_phase = pump::PumpPhase::kIdle;
  _status.pump_held = false;
  _status.pump_manual = false;
  _status.pump_starts_total = 0;
  _status.pump_starts_window = 0;
  _status.pump_starts_today = 0;
  _status.pump_remaining_ms = 0;
  _status.pump_elapsed_ms = 0;
  _status.pump_phase_total_ms = 0;
  _status.pump_run_seconds = 0;
  _status.pump_pause_minutes = 0;
  _status.pump_last_pause_ms = 0;
  _status.pump_last_run_ms = 0;
  _status.heater_pause_remaining_ms = 0;
  _status.heater_on_elapsed_ms = 0;
  _status.heater_on_total_ms = 0;
  _status.heater_on_count = 0;
  _status.heater_min_pause_s = 0;
  _status.fan_phase_remaining_ms = 0;
  _status.fan_phase_elapsed_ms = 0;
  _status.fan_phase_total_ms = 0;
  _status.fan_on_seconds = 0;
  _status.fan_off_seconds = 0;
  _status.fan_mode = settings::FanMode::kOff;
  _status.hold_remaining_ms = 0;
  configure(settings);
}

void Automation::configure(const settings::Settings& settings) noexcept {
  _settings = settings;

  _light_window = toWindow(settings.light_on, settings.light_off);
  _water_window = toWindow(settings.watering_window_start, settings.watering_window_end);
  _night_window = toWindow(settings.night_start, settings.night_end);

  _stage_config.source = settings.stage_mode == settings::StageMode::kCalendar
                             ? stage::StageSource::kCalendar
                             : stage::StageSource::kManual;
  _stage_config.manual_stage = settings.manual_stage;
  _stage_config.stage1_days = settings.stage1_days;
  _stage_config.stage2_days = settings.stage2_days;
  _stage_config.start_year = settings.grow_start_year;
  _stage_config.start_month = settings.grow_start_month;
  _stage_config.start_day = settings.grow_start_day;

  heater::HeaterParams heater_params;
  heater_params.setpoint_c10 = settings.heater_setpoint_c10;
  heater_params.hysteresis_c10 = settings.heater_hysteresis_c10;
  heater_params.min_pause_seconds = settings.heater_min_pause_s;
  _heater.configure(heater_params);

  fan::FanParams fan_params;
  fan_params.mode = settings.fan_mode;
  fan_params.day_on_s = settings.fan_day_on_s;
  fan_params.day_off_s = settings.fan_day_off_s;
  fan_params.night_on_s = settings.fan_night_on_s;
  fan_params.night_off_s = settings.fan_night_off_s;
  _fans.configure(fan_params, _night_window);
}

bool Automation::startManualWatering(uint32_t now_ms) noexcept {
  const settings::PumpStage& stage_params =
      _settings.stages[_stage.index < settings::kStageCount ? _stage.index : 0];
  _pump.configure(stage_params.run_seconds, stage_params.pause_minutes);
  return _pump.startManualRun(now_ms);
}

bool Automation::stopManualWatering(uint32_t now_ms) noexcept {
  return _pump.stopManualRun(now_ms);
}

void Automation::holdOff(uint32_t now_ms) noexcept {
  _hold_until_ms = now_ms + kHoldOffMs;
}

uint32_t Automation::holdRemainingMs(uint32_t now_ms) const noexcept {
  const int32_t remaining = static_cast<int32_t>(_hold_until_ms - now_ms);
  return remaining > 0 ? static_cast<uint32_t>(remaining) : 0;
}

void Automation::update(uint32_t now_ms, const time::DateTime& local, bool time_valid,
                        int16_t temp_c10, bool temp_valid, bool pump_permitted) noexcept {
  // Стадия: в ручном режиме время не нужно, в календарном — нужно. При
  // недостоверном времени стадия не пересчитывается: один сбой чтения RTC
  // подменял дату на мусор, стадия уезжала в 0, вместе с ней менялись
  // длительности полива, и в журнале появлялись строки auto/stage 2 → 0 подряд
  // (инцидент 2026-11-21). Держим последнюю достоверную стадию.
  const bool stage_needs_time = _stage_config.source == stage::StageSource::kCalendar;
  if (!stage_needs_time || time_valid) {
    _stage = stage::selectStage(_stage_config, local);
  } else {
    _stage.calendar_valid = false;
  }

  const uint16_t minute_of_day = time::minuteOfDay(local.hour, local.minute);
  const bool schedule_valid = time_valid;

  // Удержание после старта и после выхода из безопасного состояния: пока оно
  // активно, автоматика ничего не включает. Иначе после перезагрузки насос
  // стартовал на 0,6 с — окно полива было открыто, и реле щёлкали рядом с
  // человеком, который в этот момент осматривал установку (инцидент 2026-11-21).
  const uint32_t hold_remaining_ms = holdRemainingMs(now_ms);
  const bool held = hold_remaining_ms > 0;
  _status.hold_remaining_ms = hold_remaining_ms;

  // Полив: окно + стадия + уровень ШИМ. Нулевой ШИМ означает «полив отключён»
  // (план §3.1.9), поэтому цикл даже не запускается.
  const settings::PumpStage& stage_params =
      _settings.stages[_stage.index < settings::kStageCount ? _stage.index : 0];
  _pump.configure(stage_params.run_seconds, stage_params.pause_minutes);

  const bool window_open = schedule_valid && time::isInside(_water_window, minute_of_day);
  const bool watering_enabled = _settings.pump_pwm_level > 0;
  // Удержание не запрещает полив, а замораживает цикл: пауза продолжается после
  // восстановления, а не начинается заново (решение заказчика от 2026-11-22).
  // Поэтому `held` идёт отдельным входом, а `allowed` описывает только окно и
  // настройки стадии.
  const bool pump_allowed = window_open && watering_enabled && pump_permitted;
  // Суточный счётчик пусков живёт по местному времени: смена даты обнуляет его.
  const uint32_t day_stamp = schedule_valid
                                 ? static_cast<uint32_t>(local.year) * 10000U +
                                       static_cast<uint32_t>(local.month) * 100U + local.day
                                 : 0;
  _pump.update(now_ms, pump_allowed, held, day_stamp);

  // Освещение: без достоверного времени расписание не работает, но состояние
  // удерживается. Выключать свет на каждый сбой часов нельзя: реле щёлкало бы
  // вместе с миганием признака (инцидент 2026-11-21 — свет и насос включались и
  // выключались по кругу, пока RTC отдавал мусор).
  relays::LoadState light_state = relays::LoadState::kOff;
  if (!held) {
    light_state = schedule_valid ? light::lightState(_light_window, minute_of_day) : _last_light;
    _last_light = light_state;
  }

  // Нагрев: во время удержания температура объявляется недостоверной — это
  // выключает нагреватель и запускает минимальную паузу, то есть сразу после
  // старта он тоже не включится.
  _heater.update(now_ms, temp_c10, held ? false : temp_valid);

  // Вентиляторы: без достоверного времени периодический режим не
  // пересчитывается, состояние удерживается — иначе реле мигали бы вместе с
  // признаком времени. Во время удержания вентиляторы выключены.
  if (held) {
    _fans.update(now_ms, minute_of_day, false);
  } else if (schedule_valid) {
    _fans.update(now_ms, minute_of_day, true);
  }

  _demand.light = light_state;
  _demand.heater = _heater.isOn() ? relays::LoadState::kOn : relays::LoadState::kOff;
  _demand.compressor = relays::LoadState::kOn;  // штатное состояние (план §3.5.2)
  _demand.fans = _fans.isOn() ? relays::LoadState::kOn : relays::LoadState::kOff;
  _demand.pump_pwm = _pump.isOn() ? _settings.pump_pwm_level : 0;

  _status.stage = _stage.index;
  _status.day_number = _stage.day_number;
  _status.calendar_used = _stage.calendar_used;
  _status.calendar_valid = _stage.calendar_valid;
  _status.window_open = window_open;
  _status.night = schedule_valid && time::isInside(_night_window, minute_of_day);
  _status.light_on = light_state == relays::LoadState::kOn;
  _status.heater_on = _heater.isOn();
  _status.fans_on = _fans.isOn();
  _status.pump_phase = _pump.phase();
  _status.pump_held = held && _pump.phase() != pump::PumpPhase::kIdle;
  _status.pump_manual = _pump.isManualRun();
  _status.pump_starts_total = _pump.startsTotal();
  _status.pump_starts_window = _pump.startsInWindow();
  _status.pump_starts_today = _pump.startsToday();
  _status.pump_remaining_ms = _pump.remainingMs(now_ms);
  _status.pump_elapsed_ms = _pump.elapsedMs(now_ms);
  _status.pump_phase_total_ms = _pump.phaseDurationMs();
  _status.pump_run_seconds = _pump.runSeconds();
  _status.pump_pause_minutes = _pump.pauseMinutes();
  _status.pump_last_pause_ms = _pump.lastPauseMs();
  _status.pump_last_run_ms = _pump.lastRunMs();
  _status.heater_pause_remaining_ms = _heater.pauseRemainingMs(now_ms);
  _status.heater_on_elapsed_ms = _heater.onElapsedMs(now_ms);
  _status.heater_on_total_ms = _heater.onTotalMs();
  _status.heater_on_count = _heater.onCount();
  _status.heater_min_pause_s = _heater.minPauseSeconds();
  _status.fan_phase_remaining_ms = _fans.phaseRemainingMs(now_ms);
  _status.fan_phase_elapsed_ms = _fans.phaseElapsedMs(now_ms);
  _status.fan_phase_total_ms = _fans.phaseDurationMs();
  _status.fan_on_seconds = _fans.activeOnSeconds();
  _status.fan_off_seconds = _fans.activeOffSeconds();
  _status.fan_mode = _fans.mode();
}

}  // namespace automation
}  // namespace hydro
