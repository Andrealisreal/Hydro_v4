#pragma once

#include <cstdint>

#include "hydro/safety/safety_logic.hpp"
#include "hydro/sensors/line_probe.hpp"
#include "hydro/settings/settings.hpp"

namespace hydro {
namespace io {

/// @brief Поплавки уровня на GPIO32 (минимум) и GPIO33 (максимум).
///
/// @details Оба входа — `INPUT_PULLUP`, срабатывание определяется настройкой
/// полярности **для каждого поплавка отдельно** (вопрос Б5): на стенде провода
/// и модули бывают разными, и общая настройка заставляла бы подгонять один
/// датчик под другой.
///
/// **Ограничение физики.** При подтяжке обрыв провода читается как «не
/// сработал», то есть неотличим от нормального уровня. Поэтому адаптер
/// возвращает только kInactive и kActive; состояние kUnreliable остаётся
/// контрактом для датчика с самодиагностикой, и логика уже трактует его как
/// аварию (AGENTS.md §9.1).
class GpioFloatSwitch {
public:
  /// @brief Пин поплавка минимума (авария).
  static constexpr uint8_t kPinMin = 32;

  /// @brief Пин поплавка максимума (перелив).
  static constexpr uint8_t kPinMax = 33;

  GpioFloatSwitch() noexcept;

  /// @brief Настроить входы и запомнить полярность обоих поплавков.
  /// @param min_polarity Активный уровень поплавка минимума.
  /// @param max_polarity Активный уровень поплавка максимума.
  void begin(settings::FloatPolarity min_polarity, settings::FloatPolarity max_polarity);

  /// @brief Сменить полярность без переинициализации.
  void setPolarity(settings::FloatPolarity min_polarity,
                   settings::FloatPolarity max_polarity) noexcept;

  /// @brief Прочитать поплавок минимума.
  [[nodiscard]] safety::FloatReading readLevelMin() const noexcept;

  /// @brief Прочитать поплавок максимума.
  [[nodiscard]] safety::FloatReading readLevelMax() const noexcept;

  /// @brief Сырой электрический уровень на входе минимума.
  ///
  /// @details Нужен для диагностики: интерпретация зависит от полярности, и при
  /// неверной настройке «вода есть, а сработало» отличить ошибку настройки от
  /// замыкания можно только по сырому уровню. Показывается на мониторе.
  [[nodiscard]] bool rawLevelHighMin() const noexcept;

  /// @brief Сырой электрический уровень на входе максимума.
  [[nodiscard]] bool rawLevelHighMax() const noexcept;

  /// @brief Чем держится вход минимума снаружи, без внутренней подтяжки платы.
  ///
  /// @details Если модуль подтяжки стоит в `PULL_DOWN`, внутренняя подтяжка
  /// контроллера всё равно даёт высокий уровень, и отказ не виден. Это измерение
  /// показывает, что делает сама цепь: внешняя подтяжка, ничего или прижим к земле.
  /// @return Состояние внешней цепи; пин возвращается во вход с подтяжкой.
  [[nodiscard]] sensors::LineWiring wiringMin() const noexcept;

  /// @brief Чем держится вход максимума снаружи.
  [[nodiscard]] sensors::LineWiring wiringMax() const noexcept;

private:
  [[nodiscard]] safety::FloatReading readPin(uint8_t pin, bool active_high) const noexcept;

  bool _min_active_high;
  bool _max_active_high;
};

}  // namespace io
}  // namespace hydro