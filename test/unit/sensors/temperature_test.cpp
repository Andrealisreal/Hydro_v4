#include "hydro/sensors/temperature.hpp"

#include "test_framework.h"

namespace {

using hydro::sensors::classifyBus;
using hydro::sensors::conversionWaitExpired;
using hydro::sensors::convertReading;
using hydro::sensors::kConversionTimeMs;
using hydro::sensors::kMaxValidTempC10;
using hydro::sensors::kMinValidTempC10;
using hydro::sensors::TemperatureBus;
using hydro::sensors::TemperatureFilter;
using hydro::sensors::TempStatus;
using hydro::sensors::toString;

/// @brief Нормальное показание принимается и переводится в десятые доли.
HYDRO_TEST(TemperatureConvert, normalReading_converted) {
  int16_t value = 0;
  HYDRO_CHECK_EQ(static_cast<int>(convertReading(22.5f, value)), static_cast<int>(TempStatus::kOk));
  HYDRO_CHECK_EQ(value, 225);
}

/// @brief Отрицательная температура округляется к ближайшему.
HYDRO_TEST(TemperatureConvert, negativeReading_rounded) {
  int16_t value = 0;
  HYDRO_CHECK_EQ(static_cast<int>(convertReading(-5.25f, value)),
                 static_cast<int>(TempStatus::kOk));
  HYDRO_CHECK_EQ(value, -53);
}

/// @brief Выдержка преобразования не истекла — читать нельзя.
HYDRO_TEST(TemperatureConvert, conversionWait_notExpiredBeforeTime) {
  HYDRO_CHECK(!conversionWaitExpired(1000, 500, kConversionTimeMs));
}

/// @brief Ровно на границе выдержки чтение разрешено.
HYDRO_TEST(TemperatureConvert, conversionWait_expiredExactlyAtBoundary) {
  HYDRO_CHECK(conversionWaitExpired(500 + kConversionTimeMs, 500, kConversionTimeMs));
}

/// @brief Переполнение millis() не сдвигает выдержку.
HYDRO_TEST(TemperatureConvert, conversionWait_survivesMillisOverflow) {
  const uint32_t started = 0xFFFFFF00u;  // за 256 мс до переполнения
  // Через 272 мс после запроса (уже после переполнения) выдержка не истекла.
  HYDRO_CHECK(!conversionWaitExpired(0x00000010u, started, kConversionTimeMs));
  // Через 1024 мс — истекла.
  HYDRO_CHECK(conversionWaitExpired(0x00000300u, started, kConversionTimeMs));
}

HYDRO_TEST(TemperatureConvert, disconnectedValue_rejected) {
  int16_t value = 0;
  HYDRO_CHECK_EQ(static_cast<int>(convertReading(-127.0f, value)),
                 static_cast<int>(TempStatus::kDisconnected));
}

/// @brief Значение ниже физического предела отбраковывается.
HYDRO_TEST(TemperatureConvert, belowMinimum_rejected) {
  int16_t value = 0;
  HYDRO_CHECK_EQ(static_cast<int>(convertReading(-41.0f, value)),
                 static_cast<int>(TempStatus::kOutOfRange));
}

/// @brief Значение выше физического предела отбраковывается.
HYDRO_TEST(TemperatureConvert, aboveMaximum_rejected) {
  int16_t value = 0;
  HYDRO_CHECK_EQ(static_cast<int>(convertReading(100.5f, value)),
                 static_cast<int>(TempStatus::kOutOfRange));
}

/// @brief Границы диапазона включительно допустимы.
HYDRO_TEST(TemperatureConvert, boundaries_accepted) {
  int16_t value = 0;
  HYDRO_CHECK_EQ(
      static_cast<int>(convertReading(static_cast<float>(kMinValidTempC10) / 10.0f, value)),
      static_cast<int>(TempStatus::kOk));
  HYDRO_CHECK_EQ(value, kMinValidTempC10);
  HYDRO_CHECK_EQ(
      static_cast<int>(convertReading(static_cast<float>(kMaxValidTempC10) / 10.0f, value)),
      static_cast<int>(TempStatus::kOk));
  HYDRO_CHECK_EQ(value, kMaxValidTempC10);
}

/// @brief При ошибке выходное значение не изменяется.
HYDRO_TEST(TemperatureConvert, failure_leavesOutputUntouched) {
  int16_t value = 777;
  convertReading(-127.0f, value);
  HYDRO_CHECK_EQ(value, 777);
}

/// @brief Имена состояний пригодны для журнала.
HYDRO_TEST(TemperatureConvert, statusNames_areNotEmpty) {
  HYDRO_CHECK(toString(TempStatus::kOk)[0] != '\0');
  HYDRO_CHECK(toString(TempStatus::kDisconnected)[0] != '\0');
  HYDRO_CHECK(toString(TempStatus::kOutOfRange)[0] != '\0');
  HYDRO_CHECK(toString(TempStatus::kNoData)[0] != '\0');
}

/// @brief Найденный датчик означает исправную шину.
HYDRO_TEST(TemperatureBusTests, devicesFound_busOk) {
  HYDRO_CHECK(classifyBus(true, 1, true) == TemperatureBus::kOk);
  HYDRO_CHECK(classifyBus(false, 1, false) == TemperatureBus::kOk);
}

/// @brief Линия подтянута, но датчик молчит — питание, провод данных или датчик.
HYDRO_TEST(TemperatureBusTests, noPresenceLineHigh_reported) {
  HYDRO_CHECK(classifyBus(false, 0, true) == TemperatureBus::kNoPresence);
}

/// @brief Линия прижата к нулю — короткое, PULL_DOWN модуля или пробитый датчик.
HYDRO_TEST(TemperatureBusTests, noPresenceLineLow_lineLow) {
  HYDRO_CHECK(classifyBus(false, 0, false) == TemperatureBus::kLineLow);
}

/// @brief Импульс есть, но поиск никого не нашёл — отдельная причина.
HYDRO_TEST(TemperatureBusTests, presenceButNoDevices_notEnumerated) {
  HYDRO_CHECK(classifyBus(true, 0, true) == TemperatureBus::kNotEnumerated);
  HYDRO_CHECK(classifyBus(true, 0, false) == TemperatureBus::kNotEnumerated);
}

/// @brief Имена состояний шины пригодны для журнала.
HYDRO_TEST(TemperatureBusTests, busNames_areNotEmpty) {
  HYDRO_CHECK(toString(TemperatureBus::kOk)[0] != '\0');
  HYDRO_CHECK(toString(TemperatureBus::kNoPresence)[0] != '\0');
  HYDRO_CHECK(toString(TemperatureBus::kNotEnumerated)[0] != '\0');
  HYDRO_CHECK(toString(TemperatureBus::kLineLow)[0] != '\0');
}

}  // namespace