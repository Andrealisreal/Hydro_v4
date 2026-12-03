#pragma once

#include "hydro/settings/settings.hpp"

namespace hydro {
namespace settings {

/// @brief Поле настроек, не прошедшее проверку.
///
/// @details Идентификатор нужен, чтобы веб-страница показала понятное сообщение
/// об отказе (план §3.8.3, §10.3), а не «ошибка ввода».
enum class FieldId : uint8_t {
  kNone = 0,  ///< Проверка пройдена.
  kSchemaVersion,
  kLightOn,
  kLightOff,
  kLightInterval,
  kHeaterSetpoint,
  kHeaterHysteresis,
  kHeaterMinPause,
  kPumpPwmLevel,
  kPumpPwmFrequency,
  kWateringWindowStart,
  kWateringWindowEnd,
  kWateringWindow,
  kStageRunSeconds,
  kStagePauseMinutes,
  kStageMode,
  kManualStage,
  kStage1Days,
  kStage2Days,
  kGrowStartDate,
  kFanMode,
  kFanDayIntervals,
  kFanNightIntervals,
  kNightWindow,
  kFloatMinPolarity,  ///< Полярность поплавка минимума.
  kFloatMaxPolarity,  ///< Полярность поплавка максимума.
  kUtcOffset,
  kAirTemperatureRange,
  kHumidityRange,
};

/// @brief Результат проверки набора настроек.
struct ValidationResult {
  FieldId field;  ///< Первое неверное поле либо FieldId::kNone.

  /// @brief Проверка пройдена.
  [[nodiscard]] bool ok() const noexcept { return field == FieldId::kNone; }
};

/// @brief Имя поля для сообщения оператору.
/// @param field Идентификатор поля.
/// @return Текст на английском, годный для лога; человекочитаемый текст для
/// страницы формируется на уровне веба.
[[nodiscard]] const char* fieldName(FieldId field) noexcept;

/// @brief Проверить диапазоны и внутреннюю согласованность настроек.
///
/// @details Проверяется весь набор целиком; возвращается первое нарушение.
/// Неверный набор не должен попадать ни в работу, ни в хранилище.
///
/// @param settings Проверяемый набор.
/// @return Поле с нарушением либо FieldId::kNone.
[[nodiscard]] ValidationResult validate(const Settings& settings) noexcept;

}  // namespace settings
}  // namespace hydro