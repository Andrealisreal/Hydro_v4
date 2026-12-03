#include "hydro/sensors/line_probe.hpp"

#include "test_framework.h"

namespace {

using hydro::sensors::classifyLine;
using hydro::sensors::LineState;
using hydro::sensors::toString;

/// @brief Внешняя подтяжка подтверждена: оба измерения высокие.
HYDRO_TEST(LineProbe, bothHigh_isPulledUp) {
  HYDRO_CHECK_EQ(static_cast<int>(classifyLine(true, true)),
                 static_cast<int>(LineState::kPulledUp));
}

/// @brief Пустой пин: внутренняя подтяжка к земле его пересиливает.
HYDRO_TEST(LineProbe, weakPullDownWins_isUncertain) {
  HYDRO_CHECK_EQ(static_cast<int>(classifyLine(true, false)),
                 static_cast<int>(LineState::kUncertain));
}

/// @brief Линию не подняла даже внутренняя подтяжка: её держит земля.
HYDRO_TEST(LineProbe, pullupLoses_isHeldLow) {
  HYDRO_CHECK_EQ(static_cast<int>(classifyLine(false, false)),
                 static_cast<int>(LineState::kHeldLow));
}

/// @brief Противоречивые измерения — это отказ, а не подтяжка.
///
/// @details Если линия низкая при подтяжке к питанию и высокая при подтяжке к
/// земле, доверять нельзя ничему: такое возможно при коротком импульсе на
/// линии. Подтяжкой это не считается.
HYDRO_TEST(LineProbe, contradictory_readingsTreatedAsFault) {
  HYDRO_CHECK_EQ(static_cast<int>(classifyLine(false, true)),
                 static_cast<int>(LineState::kHeldLow));
}

/// @brief Состояния линии различимы в журнале.
HYDRO_TEST(LineProbe, toString_distinct) {
  HYDRO_CHECK(toString(LineState::kPulledUp) != toString(LineState::kUncertain));
  HYDRO_CHECK(toString(LineState::kUncertain) != toString(LineState::kHeldLow));
  HYDRO_CHECK(toString(LineState::kPulledUp) != toString(LineState::kHeldLow));
}

}  // namespace
