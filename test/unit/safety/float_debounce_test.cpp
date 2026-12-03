#include "hydro/safety/float_debounce.hpp"

#include "test_framework.h"

namespace {

using hydro::safety::FloatDebounce;

/// @brief Значение заведомо больше окна устойчивости.
constexpr uint32_t kAfterWindow = FloatDebounce::kStableMs + 1;

/// @brief Одиночный выброс не должен менять состояние.
HYDRO_TEST(FloatDebounce, SingleSpike_isIgnored) {
  FloatDebounce debounce;
  debounce.reset(false);

  HYDRO_CHECK(!debounce.feed(true, 1000));
  HYDRO_CHECK(!debounce.feed(false, 1001));
  // Выброс закончился раньше окна: состояние осталось прежним.
  HYDRO_CHECK(!debounce.stable());
  HYDRO_CHECK(!debounce.isPending());
}

/// @brief Сигнал, продержавшийся окно, принимается.
HYDRO_TEST(FloatDebounce, SustainedChange_isAccepted) {
  FloatDebounce debounce;
  debounce.reset(false);

  HYDRO_CHECK(!debounce.feed(true, 1000));
  HYDRO_CHECK(debounce.isPending());
  HYDRO_CHECK(!debounce.stable());
  HYDRO_CHECK(debounce.feed(true, 1000 + FloatDebounce::kStableMs));
  HYDRO_CHECK(debounce.stable());
  HYDRO_CHECK(!debounce.isPending());
}

/// @brief Ровно на границе окна изменение ещё не принято.
HYDRO_TEST(FloatDebounce, JustBeforeWindow_isNotAccepted) {
  FloatDebounce debounce;
  debounce.reset(false);

  debounce.feed(true, 0);
  HYDRO_CHECK(!debounce.stable());
  HYDRO_CHECK(!debounce.feed(true, FloatDebounce::kStableMs - 1));
  HYDRO_CHECK(!debounce.stable());
}

/// @brief Дребезг (много коротких переключений) не принимается.
HYDRO_TEST(FloatDebounce, Bouncing_isRejected) {
  FloatDebounce debounce;
  debounce.reset(false);

  uint32_t now = 0;
  for (uint8_t i = 0; i < 20; ++i) {
    debounce.feed(true, now);
    now += 10;
    debounce.feed(false, now);
    now += 10;
  }
  HYDRO_CHECK(!debounce.stable());
}

/// @brief Возврат к действующему состоянию отменяет незавершённое изменение.
HYDRO_TEST(FloatDebounce, ReturnToStable_cancelsPending) {
  FloatDebounce debounce;
  debounce.reset(false);

  debounce.feed(true, 0);
  HYDRO_CHECK(debounce.isPending());
  HYDRO_CHECK(!debounce.feed(false, 100));
  HYDRO_CHECK(!debounce.isPending());
  HYDRO_CHECK(!debounce.stable());
}

/// @brief Обратный переход работает так же: сработавший поплавок возвращается в норму.
HYDRO_TEST(FloatDebounce, ReleaseAlso_needsWindow) {
  FloatDebounce debounce;
  debounce.reset(true);

  HYDRO_CHECK(debounce.feed(false, 500));
  HYDRO_CHECK(debounce.stable());
  HYDRO_CHECK(!debounce.feed(false, 500 + kAfterWindow));
}

/// @brief Переполнение millis() не мешает отсчёту окна.
HYDRO_TEST(FloatDebounce, MillisOverflow_isHandled) {
  FloatDebounce debounce;
  debounce.reset(false);

  const uint32_t near_max = 0xFFFFFFFFu - 100;
  debounce.feed(true, near_max);
  // Через переполнение прошло больше окна.
  HYDRO_CHECK(debounce.feed(true, near_max + kAfterWindow));
  HYDRO_CHECK(debounce.stable());
}

/// @brief Сброс задаёт состояние немедленно, без окна.
HYDRO_TEST(FloatDebounce, Reset_appliesImmediately) {
  FloatDebounce debounce;
  debounce.reset(false);
  debounce.reset(true);
  HYDRO_CHECK(debounce.stable());
  HYDRO_CHECK(!debounce.isPending());
}

/// @brief Смена направления до истечения окна начинает отсчёт заново.
HYDRO_TEST(FloatDebounce, DirectionChange_restartsWindow) {
  FloatDebounce debounce;
  debounce.reset(false);

  debounce.feed(true, 0);
  debounce.feed(true, 400);
  // Снова «не сработал» — изменение отменено, а не продолжено.
  debounce.feed(false, 500);
  HYDRO_CHECK(!debounce.isPending());
  HYDRO_CHECK(!debounce.stable());
}

}  // namespace
