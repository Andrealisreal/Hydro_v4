#include "hydro/settings/validation.hpp"
#include "test_framework.h"

namespace {

using hydro::settings::FieldId;
using hydro::settings::kDefaults;
using hydro::settings::Settings;
using hydro::settings::validate;

/// @brief Нулевая длительность работы насоса недопустима.
HYDRO_TEST(SettingsValidationStages, runSecondsZero_rejected) {
  Settings settings = kDefaults;
  settings.stages[1].run_seconds = 0;
  HYDRO_CHECK_EQ(static_cast<int>(validate(settings).field),
                 static_cast<int>(FieldId::kStageRunSeconds));
}

/// @brief Работа насоса дольше часа недопустима.
HYDRO_TEST(SettingsValidationStages, runSecondsAboveMaximum_rejected) {
  Settings settings = kDefaults;
  settings.stages[2].run_seconds = 3601;
  HYDRO_CHECK_EQ(static_cast<int>(validate(settings).field),
                 static_cast<int>(FieldId::kStageRunSeconds));
}

/// @brief Пауза полива не может быть нулевой.
HYDRO_TEST(SettingsValidationStages, pauseMinutesZero_rejected) {
  Settings settings = kDefaults;
  settings.stages[0].pause_minutes = 0;
  HYDRO_CHECK_EQ(static_cast<int>(validate(settings).field),
                 static_cast<int>(FieldId::kStagePauseMinutes));
}

/// @brief Пауза полива не может превышать сутки.
HYDRO_TEST(SettingsValidationStages, pauseMinutesAboveOneDay_rejected) {
  Settings settings = kDefaults;
  settings.stages[0].pause_minutes = 1441;
  HYDRO_CHECK_EQ(static_cast<int>(validate(settings).field),
                 static_cast<int>(FieldId::kStagePauseMinutes));
}

/// @brief Проверяются все три стадии, а не только первая.
HYDRO_TEST(SettingsValidationStages, thirdStageInvalid_rejected) {
  Settings settings = kDefaults;
  settings.stages[2].run_seconds = 0;
  HYDRO_CHECK_EQ(static_cast<int>(validate(settings).field),
                 static_cast<int>(FieldId::kStageRunSeconds));
}

/// @brief Недопустимое значение перечисления режима стадии.
HYDRO_TEST(SettingsValidationStages, unknownStageMode_rejected) {
  Settings settings = kDefaults;
  settings.stage_mode = static_cast<hydro::settings::StageMode>(9);
  HYDRO_CHECK_EQ(static_cast<int>(validate(settings).field), static_cast<int>(FieldId::kStageMode));
}

/// @brief Номер стадии ограничен числом стадий.
HYDRO_TEST(SettingsValidationStages, manualStageOutOfRange_rejected) {
  Settings settings = kDefaults;
  settings.manual_stage = 3;
  HYDRO_CHECK_EQ(static_cast<int>(validate(settings).field),
                 static_cast<int>(FieldId::kManualStage));
}

/// @brief Последняя допустимая стадия проходит проверку.
HYDRO_TEST(SettingsValidationStages, manualStageLast_accepted) {
  Settings settings = kDefaults;
  settings.manual_stage = 2;
  HYDRO_CHECK(validate(settings).ok());
}

/// @brief Длительность стадии 1 не может быть нулевой.
HYDRO_TEST(SettingsValidationStages, stage1DaysZero_rejected) {
  Settings settings = kDefaults;
  settings.stage1_days = 0;
  HYDRO_CHECK_EQ(static_cast<int>(validate(settings).field),
                 static_cast<int>(FieldId::kStage1Days));
}

/// @brief Длительность стадии 2 не может быть нулевой.
HYDRO_TEST(SettingsValidationStages, stage2DaysZero_rejected) {
  Settings settings = kDefaults;
  settings.stage2_days = 0;
  HYDRO_CHECK_EQ(static_cast<int>(validate(settings).field),
                 static_cast<int>(FieldId::kStage2Days));
}

/// @brief Дата начала выращивания проверяется по частям.
HYDRO_TEST(SettingsValidationStages, growStartMonthZero_rejected) {
  Settings settings = kDefaults;
  settings.grow_start_month = 0;
  HYDRO_CHECK_EQ(static_cast<int>(validate(settings).field),
                 static_cast<int>(FieldId::kGrowStartDate));
}

/// @brief Год начала выращивания не может быть слишком ранним.
HYDRO_TEST(SettingsValidationStages, growStartYearTooEarly_rejected) {
  Settings settings = kDefaults;
  settings.grow_start_year = 2023;
  HYDRO_CHECK_EQ(static_cast<int>(validate(settings).field),
                 static_cast<int>(FieldId::kGrowStartDate));
}

}  // namespace