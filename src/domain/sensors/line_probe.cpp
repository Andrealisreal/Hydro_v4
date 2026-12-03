#include "hydro/sensors/line_probe.hpp"

namespace hydro {
namespace sensors {

LineWiring classifyWiring(bool plain_high, bool pullup_high) noexcept {
  // Разрядка без подтяжки не подняла линию, а слабая внутренняя подтяжка подняла:
  // снаружи линию не держит никто. Это единственный случай «пустого» контакта.
  if (!plain_high && pullup_high) {
    return LineWiring::kFloating;
  }
  // Линию держит что-то сильнее внутренней подтяжки (десятки килоом): внешний
  // резистор к земле, замыкание или прижатый датчик.
  if (!plain_high) {
    return LineWiring::kExternalPullDown;
  }
  return LineWiring::kExternalPullUp;
}

const char* toString(LineWiring wiring) noexcept {
  switch (wiring) {
    case LineWiring::kExternalPullUp:
      return "external pull-up";
    case LineWiring::kFloating:
      return "floating";
    case LineWiring::kExternalPullDown:
      return "external pull-down";
  }
  return "unknown";
}

LineState classifyLine(bool high_with_pullup, bool high_with_pulldown) noexcept {
  // Сначала отказ: если линию не подняла даже внутренняя подтяжка к питанию,
  // её держит земля. Признак отказа сильнее любых других показаний.
  if (!high_with_pullup) {
    return LineState::kHeldLow;
  }
  // Внутреннюю подтяжку к земле пересиливает только внешний резистор: у пустого
  // пина она даёт ноль. Высокий уровень в обоих случаях — единственное
  // доказательство, что подтяжка существует.
  return high_with_pulldown ? LineState::kPulledUp : LineState::kUncertain;
}

const char* toString(LineState state) noexcept {
  switch (state) {
    case LineState::kPulledUp:
      return "pulled up";
    case LineState::kUncertain:
      return "no pull-up";
    case LineState::kHeldLow:
      return "held low";
  }
  return "unknown";
}

}  // namespace sensors
}  // namespace hydro
