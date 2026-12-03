#pragma once

#include <cstdint>

#include "hydro/sensors/climate.hpp"
#include "hydro/sensors/i2c_devices.hpp"
#include "hydro/sensors/poll_schedule.hpp"
#include "hydro/sensors/sensor_interfaces.hpp"
#include "hydro/sensors/temperature.hpp"

namespace hydro {
namespace sensors {

/// @brief Период опроса температуры, мс.
///
/// @details Преобразование DS18B20 при 12 битах занимает до 750 мс; период
/// выбран с запасом, чтобы не опрашивать датчик повторно во время работы.
constexpr uint32_t kTemperaturePollMs = 2000;

/// @brief Сколько может молчать датчик, прежде чем температура считается недостоверной.
///
/// @details Требование заказчика от 2026-11-22: по температуре работает нагреватель,
/// а на нестабильной шине отдельное чтение падает через раз. На один сбой не стоит
/// отключать нагреватель, поэтому отказ не объявляется сразу: запускается окно,
/// за которое любое достоверное чтение сбрасывает отсчёт. По истечении окна без
/// достоверного измерения температура объявляется недостоверной, и нагреватель
/// выключается (AGENTS.md §9.3.4).
constexpr uint32_t kTemperatureGraceMs = 10u * 60u * 1000u;

/// @brief Период опроса шины I²C, мс.
constexpr uint32_t kI2cPollMs = 5000;

/// @brief Снимок состояния датчиков для логики и веба.
struct SensorSnapshot {
  TempStatus temperature_status;  ///< Исход последнего измерения.
  int16_t temperature_c10;        ///< Сглаженная температура, десятые доли °C.
  bool temperature_suspect;       ///< Идёт окно температуры: последнее измерение не удалось.
  I2cPollResult i2c;              ///< Состояние устройств на шине.
  bool critical_failure;          ///< Потерян критичный модуль нагрузок.
  uint32_t temperature_updates;   ///< Сколько достоверных измерений получено.
  uint32_t i2c_polls;             ///< Сколько раз опрошена шина.
};

/// @brief Неблокирующий опрос датчиков.
///
/// @details Объединяет расписание опроса, проверку значений и сглаживание.
/// Управление нагрузками читает snapshot() и не зависит от того, как именно
/// получены данные.
///
/// Порядок работы: запрос преобразования выдаётся по расписанию, результат
/// читается, когда драйвер сообщает о готовности. Между этими моментами цикл
/// продолжает работать.
class SensorHub {
public:
  /// @brief Создать координатор.
  /// @param temperature Датчик температуры.
  /// @param probe Опрос шины I²C.
  SensorHub(TemperatureSensor& temperature, DeviceProbe& probe) noexcept;

  /// @brief Запустить опрос: первый опрос выполняется сразу.
  void begin();

  /// @brief Продвинуть опрос. Вызывается из loop().
  /// @param now_ms Текущее значение millis().
  void update(uint32_t now_ms);

  /// @brief Текущий снимок состояния.
  [[nodiscard]] const SensorSnapshot& snapshot() const noexcept { return _snapshot; }

  /// @brief Идёт ли преобразование температуры.
  [[nodiscard]] bool isConverting() const noexcept { return _converting; }

  /// @brief Сглаженная температура жидкости.
  /// @return Значение в десятых долях °C; достоверно только при
  /// snapshot().temperature_status == TempStatus::kOk.
  [[nodiscard]] int16_t temperatureC10() const noexcept { return _snapshot.temperature_c10; }

  /// @brief Остаток окна температуры, мс; 0 — окно не идёт или уже истекло.
  ///
  /// @details Пока окно идёт, `snapshot().temperature_status` остаётся `kOk` и
  /// температура удерживается: на нестабильной шине один сбой не должен выключать
  /// нагреватель.
  ///
  /// @param now_ms Текущее значение millis().
  [[nodiscard]] uint32_t graceRemainingMs(uint32_t now_ms) const noexcept;

  /// @brief Идёт ли окно температуры.
  [[nodiscard]] bool isSuspect() const noexcept { return _suspect; }

private:
  void readConversion(uint32_t now_ms);
  void startConversion(uint32_t now_ms);
  void pollBus(uint32_t now_ms);

  /// @brief Учесть неудачное измерение: окно, затем недостоверность.
  ///
  /// @param status Исход неудачного чтения.
  /// @param now_ms Текущее значение millis().
  void registerTemperatureFailure(TempStatus status, uint32_t now_ms) noexcept;

  TemperatureSensor& _temperature;
  DeviceProbe& _probe;
  TemperatureFilter _filter;
  PollSchedule _temperature_schedule;
  PollSchedule _i2c_schedule;
  SensorSnapshot _snapshot;
  bool _converting;
  bool _suspect;               ///< Идёт окно: измерение не удаётся, значение держим.
  uint32_t _suspect_since_ms;  ///< Начало окна, millis().
};

}  // namespace sensors
}  // namespace hydro