#pragma once

#include <cstddef>

#include "hydro/web/status_snapshot.hpp"

namespace hydro {
namespace web {

/// @brief Capacity of the Wi-Fi configuration page.
constexpr size_t kWifiPageCapacity = 12288;

/// @brief Render the Wi-Fi and provisioning configuration page.
[[nodiscard]] bool formatWifiPage(const StatusSnapshot& snapshot, const char* notice,
                                  bool notice_ok, char* out, size_t capacity,
                                  size_t& length) noexcept;

}  // namespace web
}  // namespace hydro