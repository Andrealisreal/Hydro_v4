#include "hydro/sensors/sensor_hub.hpp"

namespace hydro {
namespace sensors {

SensorHub::SensorHub(TemperatureSensor& temperature, DeviceProbe& probe) noexcept
    : _temperature(temperature),
      _probe(probe),
      _filter(),
      _temperature_schedule(kTemperaturePollMs),
      _i2c_schedule(kI2cPollMs),
      _snapshot{},
      _converting(false),
      _suspect(false),
      _suspect_since_ms(0) {
  _snapshot.temperature_status = TempStatus::kNoData;
  _snapshot.temperature_c10 = 0;
  _snapshot.temperature_suspect = false;
  _snapshot.i2c = makePollResult(0);
  _snapshot.critical_failure = true;  // до первого опроса доверять нечему
  _snapshot.temperature_updates = 0;
  _snapshot.i2c_polls = 0;
}

void SensorHub::begin() {
  // Расписание начинается заново: первый опрос пройдёт при ближайшем update().
  _temperature_schedule = PollSchedule(kTemperaturePollMs);
  _i2c_schedule = PollSchedule(kI2cPollMs);
  _converting = false;
  _suspect = false;
  _suspect_since_ms = 0;
  // Снимок не должен держать признак окна, если сам сеанс его уже завершил.
  _snapshot.temperature_suspect = false;
}

void SensorHub::update(uint32_t now_ms) {
  readConversion(now_ms);
  startConversion(now_ms);
  pollBus(now_ms);
}

void SensorHub::readConversion(uint32_t now_ms) {
  if (!_converting || !_temperature.isConversionDone()) {
    return;
  }

  int16_t value_c10 = 0;
  const TempStatus status = _temperature.readConversion(value_c10);
  if (status == TempStatus::kOk) {
    _filter.add(value_c10);
    _snapshot.temperature_c10 = _filter.average();
    ++_snapshot.temperature_updates;
    // Достоверное измерение снимает окно: при следующем сбое оно начнётся заново,
    // а не продолжит старое.
    _suspect = false;
    _snapshot.temperature_status = TempStatus::kOk;
    _snapshot.temperature_suspect = false;
  } else {
    // Недостоверное измерение не смешиваем с достоверными: окно сбрасывается
    // только по его истечении, иначе нагреватель работал бы по устаревшему значению.
    registerTemperatureFailure(status, now_ms);
  }

  _converting = false;
  _temperature_schedule.markPolled(now_ms);
}

void SensorHub::startConversion(uint32_t now_ms) {
  if (_converting || !_temperature_schedule.isDue(now_ms)) {
    return;
  }

  _converting = _temperature.startConversion();
  if (!_converting) {
    // Преобразование не запущено — чтения не будет. Тот же окно, что и при
    // неудачном чтении: без него не стоит выключать нагреватель надолго.
    registerTemperatureFailure(TempStatus::kDisconnected, now_ms);
    _temperature_schedule.markPolled(now_ms);
  }
}

void SensorHub::registerTemperatureFailure(TempStatus status, uint32_t now_ms) noexcept {
  // Держаться не за что: до первого достоверного измерения температуры нет вовсе,
  // и окно здесь не применяем — нагреватель без достоверного значения не включает.
  if (!_filter.hasData()) {
    _snapshot.temperature_status = status;
    _snapshot.temperature_c10 = 0;
    _snapshot.temperature_suspect = false;
    _suspect = false;
    return;
  }

  // Первый сбой запускает окно. Пока оно идёт, температура остаётся достоверной
  // и значение удерживается: на нестабильной шине это разница между «отключать
  // нагреватель при каждом сбое» и «дать ему работать».
  if (!_suspect) {
    _suspect = true;
    _suspect_since_ms = now_ms;
  }
  const uint32_t elapsed = static_cast<uint32_t>(now_ms - _suspect_since_ms);
  if (elapsed >= kTemperatureGraceMs) {
    _filter.reset();
    _suspect = false;
    _snapshot.temperature_status = status;
    _snapshot.temperature_c10 = 0;
    _snapshot.temperature_suspect = false;
    return;
  }
  _snapshot.temperature_status = TempStatus::kOk;
  _snapshot.temperature_c10 = _filter.average();
  _snapshot.temperature_suspect = true;
}

uint32_t SensorHub::graceRemainingMs(uint32_t now_ms) const noexcept {
  if (!_suspect) {
    return 0;
  }
  const uint32_t elapsed = static_cast<uint32_t>(now_ms - _suspect_since_ms);
  return elapsed >= kTemperatureGraceMs ? 0 : kTemperatureGraceMs - elapsed;
}

void SensorHub::pollBus(uint32_t now_ms) {
  if (!_i2c_schedule.isDue(now_ms)) {
    return;
  }
  _snapshot.i2c = makePollResult(_probe.probeAll());
  _snapshot.critical_failure = hasCriticalFailure(_snapshot.i2c);
  ++_snapshot.i2c_polls;
  _i2c_schedule.markPolled(now_ms);
}

}  // namespace sensors
}  // namespace hydro