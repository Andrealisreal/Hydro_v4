#include "hydro/web/detail/page_assets.hpp"

#include <cstring>

#include "test_framework.h"

namespace {

bool contains(const char* text, const char* fragment) {
  return std::strstr(text, fragment) != nullptr;
}

}  // namespace

HYDRO_TEST(PageAssets, Navigation_hasDiagnosticsTab) {
  HYDRO_CHECK(contains(hydro::web::detail::kPageNav, "href=\"/diagnostics\">Диагностика</a>"));
}

HYDRO_TEST(PageAssets, MonitorScript_containsOnlyOperatorBindings) {
  HYDRO_CHECK(contains(hydro::web::detail::kMonitorStatusPollScript, "POLL_MS=1000"));
  HYDRO_CHECK(contains(hydro::web::detail::kMonitorStatusPollScript, "v-i2c-light"));
  HYDRO_CHECK(contains(hydro::web::detail::kMonitorStatusPollScript, "доступен"));
  HYDRO_CHECK(contains(hydro::web::detail::kMonitorStatusPollScript, "v-load-pump"));
  HYDRO_CHECK(!contains(hydro::web::detail::kMonitorStatusPollScript, "v-temp-scratchpad"));
  HYDRO_CHECK(!contains(hydro::web::detail::kMonitorStatusPollScript, "v-mqtt-tls-error"));
}

HYDRO_TEST(PageAssets, DiagnosticsScript_containsTechnicalBindings) {
  HYDRO_CHECK(contains(hydro::web::detail::kStatusPollScript, "v-temp-scratchpad"));
  HYDRO_CHECK(contains(hydro::web::detail::kStatusPollScript, "v-mqtt-tls-error"));
  HYDRO_CHECK(contains(hydro::web::detail::kStatusPollScript, "v-log-file-bytes"));
  HYDRO_CHECK(contains(hydro::web::detail::kStatusPollScript, "/api/status"));
}