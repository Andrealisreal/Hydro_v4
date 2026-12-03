#include "hydro/sensors/sensor_hub.hpp"

#include "fake_sensors.hpp"
#include "test_framework.h"

namespace {

using hydro::sensors::kTemperatureGraceMs;
using hydro::sensors::kTemperaturePollMs;
using hydro::sensors::SensorHub;
using hydro::sensors::TempStatus;
using hydro::test::FakeDeviceProbe;
using hydro::test::FakeTemperatureSensor;

/// @brief До первого опроса данным доверять нельзя.
HYDRO_TEST(SensorHubTests, initialSnapshot_isUntrusted) {
  FakeTemperatureSensor sensor;
  FakeDeviceProbe probe;
  SensorHub hub(sensor, probe);

  HYDRO_CHECK_EQ(static_cast<int>(hub.snapshot().temperature_status),
                 static_cast<int>(TempStatus::kNoData));
  HYDRO_CHECK(hub.snapshot().critical_failure);
  HYDRO_CHECK_EQ(hub.snapshot().temperature_updates, 0u);
}

/// @brief Первый проход запускает преобразование, но не читает результат.
HYDRO_TEST(SensorHubTests, firstUpdate_startsConversionOnly) {
  FakeTemperatureSensor sensor;
  FakeDeviceProbe probe;
  SensorHub hub(sensor, probe);
  hub.begin();

  hub.update(0);
  HYDRO_CHECK_EQ(sensor.start_count, 1);
  HYDRO_CHECK_EQ(sensor.read_count, 0);
  HYDRO_CHECK(hub.isConverting());
}

/// @brief Готовое преобразование читается и попадает в снимок.
HYDRO_TEST(SensorHubTests, conversionDone_readingApplied) {
  FakeTemperatureSensor sensor;
  sensor.celsius = 22.5f;
  FakeDeviceProbe probe;
  SensorHub hub(sensor, probe);
  hub.begin();

  hub.update(0);
  sensor.advance();
  hub.update(10);

  HYDRO_CHECK_EQ(static_cast<int>(hub.snapshot().temperature_status),
                 static_cast<int>(TempStatus::kOk));
  HYDRO_CHECK_EQ(hub.temperatureC10(), 225);
  HYDRO_CHECK_EQ(hub.snapshot().temperature_updates, 1u);
  HYDRO_CHECK(!hub.isConverting());
}

/// @brief Отсутствующий датчик даёт признак отказа, а не выдуманное значение.
HYDRO_TEST(SensorHubTests, sensorMissing_reportsDisconnected) {
  FakeTemperatureSensor sensor;
  sensor.present = false;
  FakeDeviceProbe probe;
  SensorHub hub(sensor, probe);
  hub.begin();

  hub.update(0);
  HYDRO_CHECK_EQ(static_cast<int>(hub.snapshot().temperature_status),
                 static_cast<int>(TempStatus::kDisconnected));
  HYDRO_CHECK_EQ(hub.temperatureC10(), 0);
  HYDRO_CHECK(!hub.isConverting());
}

/// @brief Отказ датчика в пределах окна не обнуляет значение: один сбой не
///        должен выключать нагреватель.
HYDRO_TEST(SensorHubTests, outOfRange_withinGrace_keepsValue) {
  FakeTemperatureSensor sensor;
  sensor.celsius = 22.0f;
  FakeDeviceProbe probe;
  SensorHub hub(sensor, probe);
  hub.begin();

  hub.update(0);
  sensor.advance();
  hub.update(10);
  HYDRO_CHECK_EQ(hub.temperatureC10(), 220);
  HYDRO_CHECK(!hub.snapshot().temperature_suspect);

  // Следующее измерение — отказ датчика.
  hub.update(kTemperaturePollMs + 10);
  sensor.celsius = -127.0f;
  sensor.advance();
  hub.update(kTemperaturePollMs + 20);

  // Внутри окна: статус остаётся ok, значение удерживается, есть подозрение.
  HYDRO_CHECK_EQ(static_cast<int>(hub.snapshot().temperature_status),
                 static_cast<int>(TempStatus::kOk));
  HYDRO_CHECK_EQ(hub.temperatureC10(), 220);
  HYDRO_CHECK(hub.snapshot().temperature_suspect);
  HYDRO_CHECK(hub.graceRemainingMs(kTemperaturePollMs + 20) > 0);
}

/// @brief Повторные отказы без достоверного измерения обнуляют значение по
///        умолчанию в конце окна.
HYDRO_TEST(SensorHubTests, graceExpired_clearsFilter) {
  FakeTemperatureSensor sensor;
  sensor.celsius = 22.0f;
  FakeDeviceProbe probe;
  SensorHub hub(sensor, probe);
  hub.begin();

  hub.update(0);
  sensor.advance();
  hub.update(10);
  HYDRO_CHECK_EQ(hub.temperatureC10(), 220);

  // Преобразование запускается, чтение даёт отказ, и так повторяется до конца окна.
  uint32_t now = kTemperaturePollMs + 10;
  sensor.celsius = -127.0f;
  bool expired = false;
  for (uint32_t step = 0; step < 400; ++step) {
    hub.update(now);
    sensor.advance();
    now += 10;
    hub.update(now);
    now += kTemperaturePollMs;
    if (!hub.snapshot().temperature_suspect) {
      expired = true;
      break;
    }
  }
  HYDRO_CHECK(expired);
  HYDRO_CHECK_EQ(static_cast<int>(hub.snapshot().temperature_status),
                 static_cast<int>(TempStatus::kDisconnected));
  HYDRO_CHECK_EQ(hub.temperatureC10(), 0);
  HYDRO_CHECK_EQ(hub.graceRemainingMs(now), 0u);
}

/// @brief Достоверное измерение снимает окно: следующий сбой начинает его заново.
HYDRO_TEST(SensorHubTests, validReading_resetsGraceWindow) {
  FakeTemperatureSensor sensor;
  sensor.celsius = 22.0f;
  FakeDeviceProbe probe;
  SensorHub hub(sensor, probe);
  hub.begin();

  hub.update(0);
  sensor.advance();
  hub.update(10);
  HYDRO_CHECK_EQ(hub.temperatureC10(), 220);

  // Первый отказ запускает окно.
  hub.update(kTemperaturePollMs + 10);
  sensor.celsius = -127.0f;
  sensor.advance();
  hub.update(kTemperaturePollMs + 20);
  HYDRO_CHECK(hub.snapshot().temperature_suspect);

  // Достоверное измерение посреди окна.
  hub.update(3 * kTemperaturePollMs);
  sensor.celsius = 22.0f;
  sensor.advance();
  hub.update(3 * kTemperaturePollMs + 10);
  HYDRO_CHECK(!hub.snapshot().temperature_suspect);
  HYDRO_CHECK_EQ(hub.graceRemainingMs(3 * kTemperaturePollMs + 10), 0u);

  // Сбой снова начинает окно с самого начала, а не продолжает старое.
  hub.update(5 * kTemperaturePollMs);
  sensor.celsius = -127.0f;
  sensor.advance();
  hub.update(5 * kTemperaturePollMs + 10);
  HYDRO_CHECK(hub.snapshot().temperature_suspect);
  HYDRO_CHECK(hub.graceRemainingMs(5 * kTemperaturePollMs + 10) >= kTemperatureGraceMs - 20);
}

/// @brief Failed start of a conversion keeps the value, exactly like a failed read.
HYDRO_TEST(SensorHubTests, failedStart_keepsValueWithinGrace) {
  FakeTemperatureSensor sensor;
  sensor.celsius = 22.0f;
  FakeDeviceProbe probe;
  SensorHub hub(sensor, probe);
  hub.begin();

  hub.update(0);
  sensor.advance();
  hub.update(10);
  HYDRO_CHECK_EQ(hub.temperatureC10(), 220);

  // Датчик исчезает: преобразование не запускается, чтения не будет.
  sensor.present = false;
  hub.update(kTemperaturePollMs + 10);

  HYDRO_CHECK_EQ(static_cast<int>(hub.snapshot().temperature_status),
                 static_cast<int>(TempStatus::kOk));
  HYDRO_CHECK_EQ(hub.temperatureC10(), 220);
  HYDRO_CHECK(hub.snapshot().temperature_suspect);
}

/// @brief До первого достоверного измерения окно не применяется: держаться
///        не за что.
HYDRO_TEST(SensorHubTests, failureBeforeAnyReading_hasNoGrace) {
  FakeTemperatureSensor sensor;
  sensor.present = false;
  FakeDeviceProbe probe;
  SensorHub hub(sensor, probe);
  hub.begin();

  hub.update(0);
  hub.update(100000);
  HYDRO_CHECK_EQ(static_cast<int>(hub.snapshot().temperature_status),
                 static_cast<int>(TempStatus::kDisconnected));
  HYDRO_CHECK_EQ(hub.temperatureC10(), 0);
  HYDRO_CHECK(!hub.snapshot().temperature_suspect);
  HYDRO_CHECK_EQ(hub.graceRemainingMs(100000), 0u);
}

/// @brief Перевёртывание millis() не сбивает окно.
HYDRO_TEST(SensorHubTests, millisOverflow_doesNotBreakGrace) {
  FakeTemperatureSensor sensor;
  sensor.celsius = 22.0f;
  FakeDeviceProbe probe;
  SensorHub hub(sensor, probe);
  hub.begin();

  hub.update(0);
  sensor.advance();
  hub.update(10);
  HYDRO_CHECK_EQ(hub.temperatureC10(), 220);

  // Отказ накануне переполнения millis(), затем чтение после него.
  const uint32_t before = 0xFFFFFFF0;
  hub.update(before);
  sensor.celsius = -127.0f;
  sensor.advance();
  hub.update(static_cast<uint32_t>(before + 10u));

  HYDRO_CHECK(hub.snapshot().temperature_suspect);
  HYDRO_CHECK_EQ(hub.temperatureC10(), 220);
  HYDRO_CHECK(hub.graceRemainingMs(static_cast<uint32_t>(before + 10u)) > 0);
}

/// @brief Повторный begin очищает окно: значения не переживут перезапуск.
HYDRO_TEST(SensorHubTests, begin_clearsGraceWindow) {
  FakeTemperatureSensor sensor;
  sensor.celsius = 22.0f;
  FakeDeviceProbe probe;
  SensorHub hub(sensor, probe);
  hub.begin();

  hub.update(0);
  sensor.advance();
  hub.update(10);
  hub.update(kTemperaturePollMs + 10);
  sensor.celsius = -127.0f;
  sensor.advance();
  hub.update(kTemperaturePollMs + 20);
  HYDRO_CHECK(hub.snapshot().temperature_suspect);

  hub.begin();
  HYDRO_CHECK(!hub.snapshot().temperature_suspect);
  HYDRO_CHECK_EQ(hub.graceRemainingMs(kTemperaturePollMs + 20), 0u);
}

/// @brief Преобразование не перезапускается, пока не прочитано.
HYDRO_TEST(SensorHubTests, conversionNotRestartedWhilePending) {
  FakeTemperatureSensor sensor;
  FakeDeviceProbe probe;
  SensorHub hub(sensor, probe);
  hub.begin();

  hub.update(0);
  hub.update(100);
  hub.update(500);
  HYDRO_CHECK_EQ(sensor.start_count, 1);
}

/// @brief Шина опрашивается на первом проходе.
HYDRO_TEST(SensorHubTests, firstUpdate_pollsBus) {
  FakeTemperatureSensor sensor;
  FakeDeviceProbe probe;
  probe.mask = 0x0F;
  SensorHub hub(sensor, probe);
  hub.begin();

  hub.update(0);
  HYDRO_CHECK_EQ(probe.probe_count, 1);
  HYDRO_CHECK_EQ(hub.snapshot().i2c_polls, 1u);
  HYDRO_CHECK(!hub.snapshot().critical_failure);
}

/// @brief Потеря критичного модуля фиксируется в снимке.
HYDRO_TEST(SensorHubTests, criticalModuleMissing_flagged) {
  FakeTemperatureSensor sensor;
  FakeDeviceProbe probe;
  probe.mask = 0x0F & ~(1u << 1);  // нет 0x09
  SensorHub hub(sensor, probe);
  hub.begin();

  hub.update(0);
  HYDRO_CHECK(hub.snapshot().critical_failure);
}

/// @brief Шина не опрашивается повторно до истечения периода.
HYDRO_TEST(SensorHubTests, busNotPolledBeforePeriod) {
  FakeTemperatureSensor sensor;
  FakeDeviceProbe probe;
  SensorHub hub(sensor, probe);
  hub.begin();

  hub.update(0);
  hub.update(1000);
  hub.update(4999);
  HYDRO_CHECK_EQ(probe.probe_count, 1);

  hub.update(5000);
  HYDRO_CHECK_EQ(probe.probe_count, 2);
}

/// @brief Восстановление модуля снимает признак аварии.
HYDRO_TEST(SensorHubTests, moduleRecovered_clearsFailure) {
  FakeTemperatureSensor sensor;
  FakeDeviceProbe probe;
  probe.mask = 0x00;
  SensorHub hub(sensor, probe);
  hub.begin();

  hub.update(0);
  HYDRO_CHECK(hub.snapshot().critical_failure);

  probe.mask = 0x0F;
  hub.update(5000);
  HYDRO_CHECK(!hub.snapshot().critical_failure);
}

/// @brief Сглаживание работает на нескольких достоверных измерениях.
HYDRO_TEST(SensorHubTests, multipleReadings_areSmoothed) {
  FakeTemperatureSensor sensor;
  FakeDeviceProbe probe;
  SensorHub hub(sensor, probe);
  hub.begin();

  uint32_t now = 0;
  const float values[] = {20.0f, 20.0f, 20.0f, 24.0f};
  for (uint8_t i = 0; i < 4; ++i) {
    hub.update(now);
    sensor.celsius = values[i];
    sensor.advance();
    now += 10;
    hub.update(now);
    now += 2000;
  }

  // Среднее по окну из четырёх: (200+200+200+240)/4 = 210.
  HYDRO_CHECK_EQ(hub.temperatureC10(), 210);
  HYDRO_CHECK_EQ(hub.snapshot().temperature_updates, 4u);
}

}  // namespace