#pragma once

#include <cstdint>

#include "hydro/time/date_time.hpp"

namespace hydro {
namespace stage {

/// @brief Источник номера стадии (план §3.6.2).
enum class StageSource : uint8_t {
  kManual = 0,    ///< Стадия задана номером вручную.
  kCalendar = 1,  ///< Стадия считается по календарю от даты начала.
};

/// @brief Конфигурация выбора стадии.
struct StageConfig {
  StageSource source;    ///< Ручной режим или календарь.
  uint8_t manual_stage;  ///< Номер стадии вручную, 0…2.
  uint8_t stage1_days;   ///< Длительность стадии 1, дни.
  uint8_t stage2_days;   ///< Длительность стадии 2, дни.
  uint16_t start_year;   ///< Дата начала выращивания.
  uint8_t start_month;
  uint8_t start_day;
};

/// @brief Результат выбора стадии.
struct StageInfo {
  uint8_t index;        ///< Номер стадии, 0…2.
  uint16_t day_number;  ///< День выращивания с 1; 0 — неизвестен.
  uint16_t stage_day;   ///< День внутри стадии с 1; 0 — неизвестен.
  bool calendar_used;   ///< Стадия взята из календаря.
  bool calendar_valid;  ///< Календарь пригоден: дата начала корректна и наступила.
};

/// @brief Выбрать стадию выращивания (план §3.6).
///
/// @details В ручном режиме номер берётся из настроек. В календарном — считается
/// от даты начала: стадия 1 длится `stage1_days`, стадия 2 — `stage2_days`,
/// дальше стадия 3 до конца выращивания.
///
/// Если календарь непригоден (дата начала некорректна или ещё не наступила),
/// возвращается стадия 1 с `calendar_valid = false`: логика не угадывает, а
/// сообщает о проблеме наружу.
///
/// @param config Конфигурация.
/// @param local Местное время установки.
[[nodiscard]] StageInfo selectStage(const StageConfig& config,
                                    const time::DateTime& local) noexcept;

}  // namespace stage
}  // namespace hydro