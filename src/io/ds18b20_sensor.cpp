#include "hydro/io/ds18b20_sensor.hpp"

#include <Arduino.h>

#include "hydro/io/line_wiring_probe.hpp"

namespace hydro {
namespace io {

namespace {

/// @brief Команда 1-Wire «преобразовать температуру» (DS18B20).
constexpr uint8_t kConvertTemperature = 0x44;

/// @brief Команда 1-Wire «прочитать скрэтпад» (DS18B20).
constexpr uint8_t kReadScratchpad = 0xBE;

/// @brief Сколько раз повторять прямое чтение скрэтпада за один цикл.
///
/// @details На «на грани» шине отдельное чтение проходит редко, но вероятность не
/// нулевая: повтор подряд стоит около миллисекунды, а даёт независимую попытку.
constexpr uint8_t kDirectReadAttempts = 10;

/// @brief Команда 1-Wire «прочитать источник питания» (DS18B20).
constexpr uint8_t kReadPowerSupply = 0xB4;

/// @brief Режим пина 1-Wire в покое: вход с внутренней подтяжкой к питанию.
///
/// @details При прямом подключении датчика к плате внешнего резистора может не
/// быть: без подтяжки линия «висит в воздухе» и читается нулями (проверено на
/// плате 2026-11-22 — `line_wiring = floating`, ложное 0,0 °C). OneWire на ESP32
/// управляет только регистром разрешения выхода (`directModeInput`), поэтому
/// подтяжка, включённая через `pinMode`, сохраняется на всё время обмена.
constexpr uint8_t kIdlePinMode = INPUT_PULLUP;

}  // namespace

Ds18b20Sensor::Ds18b20Sensor() noexcept
    : _wire(kPin),
      _sensors(&_wire),
      _device_count(0),
      _conversion_pending(false),
      _presence(false),
      _parasite(false),
      _conversion_started_ms(0),
      _reset_tries(0),
      _reset_hits(0),
      _search_fails(0),
      _line_state(sensors::LineState::kPulledUp),
      _line_wiring(sensors::LineWiring::kFloating),
      _recovery_attempts(0),
      _recovery_successes(0),
      _direct_pending(false),
      _direct_reads(0),
      _direct_hits(0),
      _rescan(kRescanIntervalMs) {
  for (uint8_t index = 0; index < 9; ++index) {
    _scratchpad[index] = 0;
  }
}

bool Ds18b20Sensor::begin() {
  // `OneWire::begin()` оставляет пин без подтяжки. При прямом подключении датчика
  // внешнего резистора нет, поэтому подтяжку включаем до первого поиска: без неё
  // линия читается нулями и датчик не найдётся никогда.
  restoreLineIdle();
  _sensors.begin();
  // Ожидание внутри requestTemperatures() остановило бы цикл управления.
  _sensors.setWaitForConversion(false);
  _sensors.setResolution(kResolutionBits);
  _device_count = _sensors.getDeviceCount();
  _presence = _device_count > 0;
  // Шина уже в покое: проверяем, есть ли подтяжка вообще.
  _line_state = probeLine();
  _rescan = sensors::PollSchedule(kRescanIntervalMs);
  _conversion_pending = false;
  return _device_count > 0;
}

void Ds18b20Sensor::restoreLineIdle() noexcept {
  // Подтяжка включена всегда, а не только на время обмена: `OneWire` на ESP32
  // трогает лишь регистр разрешения выхода, поэтому `INPUT_PULLUP` держится между
  // обращениями к шине. Иначе линия без внешнего резистора читалась бы нулями.
  pinMode(kPin, kIdlePinMode);
}

sensors::LineState Ds18b20Sensor::probeLine() {
  // Один уровень покоя ничего не доказывает: пин без внешней подтяжки «висит в
  // воздухе» и тоже читается высоким, поэтому отвалившийся провод выглядел бы
  // как исправная подтяжка. Меряем дважды: со слабой внутренней подтяжкой к
  // питанию (десятки килоом) и к земле. Внешний резистор 1 кОм перевешивает
  // подтяжку к земле, пустой пин — нет.
  pinMode(kPin, INPUT_PULLUP);
  delayMicroseconds(kLineSettleUs);
  const bool high_with_pullup = digitalRead(kPin) != 0;

  pinMode(kPin, INPUT_PULLDOWN);
  delayMicroseconds(kLineSettleUs);
  const bool high_with_pulldown = digitalRead(kPin) != 0;

  // OneWire рассчитан на вход без подтяжки, иначе непонятно, кто держит линию.
  // Затем возвращаем рабочий режим: шина должна остаться подтянутой, а не висеть.
  restoreLineIdle();
  return sensors::classifyLine(high_with_pullup, high_with_pulldown);
}

bool Ds18b20Sensor::recoverFromHeldLow() {
  // Удержание DQ в нуле дольше паспортного импульса сброса обесточивает датчик на
  // паразитном питании и перезапускает его конечный автомат. Приём помогает, когда
  // линию держит сам датчик; при замыкании провода уровень не изменится, поэтому
  // число попыток ограничено (sensors::kMaxRecoveryAttempts).
  ++_recovery_attempts;
  pinMode(kPin, OUTPUT);
  digitalWrite(kPin, LOW);
  delay(kRecoveryHoldMs);
  restoreLineIdle();
  delay(kRecoverySettleMs);

  // Линия должна подняться: OUTPUT снят, подтяжка снова работает. Высокий уровень
  // здесь — признак, что залипание снято.
  const bool released = digitalRead(kPin) != 0;
  if (released) {
    ++_recovery_successes;
  }
  _line_state = probeLine();
  return released;
}

bool Ds18b20Sensor::startDirectConversion() {
  // На шине один датчик, поэтому ROM-адрес не нужен: SKIP ROM + CONVERT_T.
  // Этот путь спасает, когда импульс присутствия проходит, а 64 бита адреса
  // теряются на «на грани» шине (2026-11-22: присутствие в 48 % сбросов,
  // ROM-поиск — ни разу).
  if (_wire.reset() != 1) {
    return false;
  }
  _wire.skip();
  _wire.write(kConvertTemperature);
  _direct_pending = true;
  _conversion_started_ms = millis();
  return true;
}

sensors::TempStatus Ds18b20Sensor::readDirectConversion(int16_t& out) noexcept {
  _direct_pending = false;
  // Повторяем чтение до первого верного CRC: на «на грани» шине это единственный
  // способ получить температуру, когда ROM-поиск не проходит вовсе.
  for (uint8_t attempt = 0; attempt < kDirectReadAttempts; ++attempt) {
    ++_direct_reads;
    if (_wire.reset() != 1) {
      continue;
    }
    _wire.skip();
    _wire.write(kReadScratchpad);
    uint8_t data[9];
    for (uint8_t index = 0; index < 9; ++index) {
      data[index] = _wire.read();
      _scratchpad[index] = data[index];
    }
    const sensors::TempStatus status = sensors::decodeScratchpad(data, 9, out);
    if (status == sensors::TempStatus::kOk) {
      ++_direct_hits;
      return status;
    }
    if (status == sensors::TempStatus::kOutOfRange) {
      // CRC верен, но значение вне пределов: повтор не поможет, датчик сообщает
      // именно это.
      return status;
    }
  }
  return sensors::TempStatus::kDisconnected;
}

sensors::TemperatureBus Ds18b20Sensor::busState() const noexcept {
  const bool line_high = _line_state != sensors::LineState::kHeldLow;
  return sensors::classifyBus(_presence, _device_count, line_high);
}

bool Ds18b20Sensor::startConversion() {
  if (_device_count == 0) {
    // Сначала обычный путь: он же обновляет диагностику шины.
    rescanIfPresent();
    if (_device_count == 0) {
      // Импульс присутствия есть, а ROM-адрес не читается. На шине один датчик,
      // поэтому обходимся без адреса: SKIP ROM + CONVERT_T.
      return startDirectConversion();
    }
  }
  _conversion_pending = _sensors.requestTemperatures().result;
  _conversion_started_ms = millis();
  if (!_conversion_pending) {
    return false;
  }
  _parasite = _sensors.isParasitePowerMode();
  return true;
}

bool Ds18b20Sensor::rescanIfPresent() {
  const uint32_t now_ms = millis();
  if (!_rescan.isDue(now_ms)) {
    return false;
  }

  // Сначала дешёвая проверка: достоверность подтяжки и импульс присутствия
  // (два чтения уровня и один сброс шины, порядка десятков микросекунд). Линию
  // проверяем до сброса. Полный поиск с задержками выполняем только если
  // кто-то ответил — иначе короткий цикл платил бы за обрыв линии каждые 5 с.
  _line_state = probeLine();
  // Залипшую линию бессмысленно сбрасывать: `reset()` вернёт «нет присутствия»
  // независимо от состояния датчика. Сначала пробуем поднять её удержанием в нуле —
  // приём обесточивает датчик и перезапускает его. Если линия держится проводом,
  // попытки прекращаются по счётчику, и дальше работает обычная диагностика.
  if (sensors::recoveryWorthTrying(_line_state, _device_count, _recovery_attempts)) {
    recoverFromHeldLow();
  }

  // Отдельно измеряем, чем линия держится снаружи: внутренняя подтяжка платы
  // маскирует модуль, стоящий в PULL_DOWN (проверка 2026-11-21).
  _line_wiring = measureLineWiring(kPin);
  // Замер оставляет пин без подтяжки: до поиска возвращаем рабочий режим, иначе
  // первый же сброс шины шёл бы по неподтянутой линии.
  restoreLineIdle();
  _line_state = probeLine();

  _presence = false;
  for (uint8_t attempt = 0; attempt < kPresenceAttempts && !_presence; ++attempt) {
    ++_reset_tries;
    if (_wire.reset() == 1) {
      _presence = true;
      ++_reset_hits;
    }
  }
  if (!_presence) {
    _rescan.markPolled(now_ms);
    return false;
  }

  // Поиск заново: getDeviceCount() у DallasTemperature отдаёт кэш begin(),
  // поэтому датчик, подключённый после старта, иначе не найдётся никогда
  // (инцидент 2026-11-21: датчик работал, но после перезагрузки остался
  // «disconnected» до следующей перезагрузки).
  //
  // При «на грани» шине (плохой контакт, слабый уровень нуля) импульс присутствия
  // проходит, а биты адреса теряются: один поиск может не найти устройство,
  // следующий — найти. Поэтому kSearchAttempts попыток подряд, прежде чем
  // отложить датчик до следующего цикла.
  for (uint8_t attempt = 0; attempt < kSearchAttempts && _device_count == 0; ++attempt) {
    _sensors.begin();
    _device_count = _sensors.getDeviceCount();
    if (_device_count == 0) {
      ++_search_fails;
    }
  }
  if (_device_count == 0) {
    // Присутствие есть, а адрес прочитать не удалось. На шине один датчик, поэтому
    // адрес не нужен: SKIP ROM + READ POWER SUPPLY скажет, питается ли он от линии
    // данных — это отличает неподключённый вывод питания от проблемы с сигналом.
    //
    // Опрос выполняется только при импульсе присутствия: без него линия читается
    // как «единица», и получилось бы ложное «внешнее питание».
    if (_wire.reset() == 1) {
      _wire.skip();
      _wire.write(kReadPowerSupply);
      _parasite = _wire.read_bit() == 0;
    }
  }
  _presence = _device_count > 0;
  _rescan.markPolled(now_ms);
  return _device_count > 0;
}

bool Ds18b20Sensor::isConversionDone() const noexcept {
  if (!_conversion_pending && !_direct_pending) {
    return false;
  }
  // Ждём паспортное время преобразования, а флаг занятости читаем только после
  // него. Один флаг недостаточен: датчик, не поддерживающий его (и любой датчик
  // на паразитном питании), отвечает «готово» сразу, и чтение скрэтчпада во
  // время преобразования даёт CRC-ошибку, то есть −127 °C.
  if (!sensors::conversionWaitExpired(millis(), _conversion_started_ms,
                                      sensors::kConversionTimeMs)) {
    return false;
  }
  if (_direct_pending) {
    // Прямой путь не читает флаг занятости: он опрашивает шину без адреса.
    return true;
  }
  return _sensors.isConversionComplete();
}

sensors::TempStatus Ds18b20Sensor::readConversion(int16_t& out) noexcept {
  if (_direct_pending) {
    return readDirectConversion(out);
  }
  _conversion_pending = false;
  if (_device_count == 0) {
    return sensors::TempStatus::kDisconnected;
  }
  const float celsius = _sensors.getTempCByIndex(0);
  const sensors::TempStatus status = sensors::convertReading(celsius, out);
  if (status == sensors::TempStatus::kDisconnected) {
    // Датчик пропал между поисками. Забываем его: иначе `devices` показывал бы
    // несуществующее устройство, а повторный поиск не запускался бы никогда
    // (он включается только при нулевом счётчике). Код −127 °C — это всегда
    // срыв обмена, а не измерение.
    _device_count = 0;
    _presence = false;
  }
  return status;
}

}  // namespace io
}  // namespace hydro