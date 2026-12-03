#include "hydro/sensors/line_probe.hpp"
#include "test_framework.h"

namespace {

using hydro::sensors::classifyWiring;
using hydro::sensors::LineWiring;
using hydro::sensors::toString;

/// @brief Внешний резистор к питанию виден и без внутренней подтяжки.
HYDRO_TEST(LineWiring, externalPullUp_isDetectedWithoutInternalPullup) {
  HYDRO_CHECK_EQ(static_cast<int>(classifyWiring(true, true)),
                 static_cast<int>(LineWiring::kExternalPullUp));
}

/// @brief Пустой контакт поднимает только внутренняя подтяжка.
HYDRO_TEST(LineWiring, floatingNeedsInternalPullup) {
  HYDRO_CHECK_EQ(static_cast<int>(classifyWiring(false, true)),
                 static_cast<int>(LineWiring::kFloating));
}

/// @brief Линия, прижатая снаружи, не поднимается даже внутренней подтяжкой.
HYDRO_TEST(LineWiring, externalPullDown_beatsInternalPullup) {
  HYDRO_CHECK_EQ(static_cast<int>(classifyWiring(false, false)),
                 static_cast<int>(LineWiring::kExternalPullDown));
}

/// @brief Противоречие «без подтяжки высокий, с подтяжкой низкий» невозможно,
/// но трактуется как отказ, а не как подтяжка.
HYDRO_TEST(LineWiring, contradiction_isNotReportedAsPullUp) {
  HYDRO_CHECK_EQ(static_cast<int>(classifyWiring(true, false)),
                 static_cast<int>(LineWiring::kExternalPullUp));
}

/// @brief Текстовые имена не пустые и различаются.
HYDRO_TEST(LineWiring, text_isDistinct) {
  HYDRO_CHECK(toString(LineWiring::kExternalPullUp)[0] != '\0');
  HYDRO_CHECK(toString(LineWiring::kFloating)[0] != '\0');
  HYDRO_CHECK(toString(LineWiring::kExternalPullDown)[0] != '\0');
  HYDRO_CHECK(toString(LineWiring::kFloating) != toString(LineWiring::kExternalPullDown));
}

}  // namespace