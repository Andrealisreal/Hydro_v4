#pragma once

#include <cstdint>

#include "hydro/fan/fan_logic.hpp"
#include "hydro/heater/heater_logic.hpp"
#include "hydro/pump/pump_cycle.hpp"
#include "hydro/relays/loads.hpp"
#include "hydro/settings/settings.hpp"
#include "hydro/stage/stage_calendar.hpp"
#include "hydro/time/date_time.hpp"

namespace hydro {
namespace automation {

/// @brief Снимок состояния автоматики для журнала и веба.
struct AutomationStatus {
  uint8_t stage;                 ///< Номер стадии, 0…2.
  uint16_t day_number;           ///< День выращивания с 1; 0 — неизвестен.
  bool calendar_used;            ///< Стадия взята из календаря.
  bool calendar_valid;           ///< Календарь пригоден.
  bool window_open;              ///< Окно автополива открыто.
  bool night;                    ///< Сейчас ночь по настройкам.
  bool light_on;                 ///< Освещение включено.
  bool heater_on;                ///< Нагреватель включён.
  bool fans_on;                  ///< Вентиляторы включены.
  pump::PumpPhase pump_phase;    ///< Фаза цикла полива.
  bool pump_held;                ///< Цикл заморожен удержанием: таймер стоит.
  bool pump_manual;              ///< Текущая рабочая фаза запущена вручную из веба.
  uint32_t pump_starts_total;    ///< Пусков насоса всего.
  uint32_t pump_starts_window;   ///< Пусков насоса в текущем окне.
  uint32_t pump_starts_today;    ///< Пусков насоса за текущие сутки.
  uint32_t pump_remaining_ms;    ///< Остаток текущей фазы, мс.
  uint32_t pump_elapsed_ms;      ///< Сколько текущая фаза уже длится, мс.
  uint32_t pump_phase_total_ms;  ///< Полная длительность текущей фазы, мс.
  uint16_t pump_run_seconds;     ///< Настроенная работа насоса, с.
  uint16_t pump_pause_minutes;   ///< Настроенная пауза насоса, мин.
  uint32_t pump_last_pause_ms;   ///< Сколько длилась последняя завершённая пауза, мс.
  uint32_t pump_last_run_ms;     ///< Сколько длился последний рабочий интервал, мс.

  // Нагрев: пауза между включениями и накопленное время работы.
  uint32_t heater_pause_remaining_ms;  ///< Остаток минимальной паузы, мс; 0 — пауза не действует.
  uint32_t heater_on_elapsed_ms;       ///< Сколько длится текущее включение, мс.
  uint32_t heater_on_total_ms;         ///< Суммарное время работы с запуска, мс.
  uint32_t heater_on_count;            ///< Сколько раз нагреватель включался.
  uint16_t heater_min_pause_s;         ///< Настроенная минимальная пауза, с.

  // Вентиляторы: текущая фаза периодического режима.
  uint32_t fan_phase_remaining_ms;  ///< Остаток текущей фазы, мс.
  uint32_t fan_phase_elapsed_ms;    ///< Сколько текущая фаза уже длится, мс.
  uint32_t fan_phase_total_ms;      ///< Полная длительность текущей фазы, мс.
  uint16_t fan_on_seconds;          ///< Действующий рабочий интервал, с.
  uint16_t fan_off_seconds;         ///< Действующий интервал паузы, с.
  settings::FanMode fan_mode;       ///< Режим работы вентиляторов.

  // Удержание после старта и после выхода из безопасного состояния.
  uint32_t hold_remaining_ms;  ///< Остаток удержания, мс; 0 — автоматика работает штатно.
};

/// @brief Сколько после старта (и после выхода из безопасного состояния)
/// нагрузки остаются выключенными.
///
/// @details Инцидент 2026-11-21: сразу после перезагрузки автоматика включала
/// свет, вентиляторы и насос — окно полива было открыто, и реле щёлкали рядом с
/// человеком, который в этот момент проверял установку. Требование заказчика:
/// после перезагрузки ничего не включать. Пауза даёт время осмотреться, а
/// оператор при необходимости пользуется сервисным режимом.
constexpr uint32_t kHoldOffMs = 15000;

/// @brief Координатор автоматики (план §3.1–§3.6).
///
/// @details Собирает решения пяти автоматов в один требуемый набор нагрузок.
/// Сам ничего не записывает в железо: результат передаётся в
/// `safety::clampDemand()` и только потом в реле. Поэтому запрет безопасности
/// невозможно обойти, даже если автоматика о нём не знает.
///
/// Компрессор всегда включён: это штатное состояние работающей установки
/// (план §3.5.2), а его физическое состояние определяется НЗ-контактом.
class Automation {
public:
  /// @brief Создать координатор.
  /// @param settings Набор настроек; копируется внутрь.
  explicit Automation(const settings::Settings& settings) noexcept;

  /// @brief Применить новый набор настроек.
  ///
  /// @details Циклы и счётчики не сбрасываются: изменение уставки не должно
  /// прерывать текущий полив или паузу.
  void configure(const settings::Settings& settings) noexcept;

  /// @brief Пересчитать требуемое состояние нагрузок.
  /// @param now_ms Текущее значение millis().
  /// @param local Местное время установки.
  /// @param time_valid Время достоверно; без него расписания не работают.
  /// @param temp_c10 Температура жидкости, десятые доли °C.
  /// @param temp_valid Температура достоверна.
  /// @param pump_permitted Насос разрешён правилами безопасности.
  void update(uint32_t now_ms, const time::DateTime& local, bool time_valid, int16_t temp_c10,
              bool temp_valid, bool pump_permitted) noexcept;

  /// @brief Требуемое состояние нагрузок (до применения запретов).
  [[nodiscard]] const relays::LoadDemand& demand() const noexcept { return _demand; }

  /// @brief Снимок состояния для журнала и веба.
  [[nodiscard]] const AutomationStatus& status() const noexcept { return _status; }

  /// @brief Номер текущей стадии.
  [[nodiscard]] uint8_t stageIndex() const noexcept { return _stage.index; }

  /// @brief Запустить рабочую фазу текущей стадии немедленно после проверки условий.
  /// @param now_ms Текущее значение millis().
  /// @return false, если текущий цикл не может начать разовую фазу.
  bool startManualWatering(uint32_t now_ms) noexcept;

  /// @brief Остановить разовый полив и начать паузу текущей стадии.
  /// @param now_ms Текущее значение millis().
  /// @return false, если разовый полив не выполняется.
  bool stopManualWatering(uint32_t now_ms) noexcept;

  /// @brief Удержать нагрузки выключенными ещё kHoldOffMs от текущего момента.
  ///
  /// @details Вызывается при старте (через конструктор) и каждый проход, пока
  /// правила защиты требуют безопасного состояния. Так после потери модулей
  /// нагрузки не включаются в ту же секунду, как связь вернулась.
  void holdOff(uint32_t now_ms) noexcept;

  /// @brief Остаток удержания, мс; 0 — автоматика работает штатно.
  [[nodiscard]] uint32_t holdRemainingMs(uint32_t now_ms) const noexcept;

private:
  settings::Settings _settings;
  stage::StageConfig _stage_config;
  time::DailyWindow _light_window;
  time::DailyWindow _water_window;
  time::DailyWindow _night_window;
  pump::PumpCycle _pump;
  heater::HeaterController _heater;
  fan::FanController _fans;
  stage::StageInfo _stage;
  relays::LoadDemand _demand;
  relays::LoadState _last_light;  ///< Последнее состояние света: удерживается без времени.
  uint32_t _hold_until_ms;        ///< До этого момента нагрузки выключены.
  AutomationStatus _status;
};

}  // namespace automation
}  // namespace hydro