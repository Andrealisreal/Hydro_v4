#pragma once

#include <atomic>
#include <cstdint>

#include "hydro/net/wifi_settings.hpp"
#include "hydro/web/wifi_form.hpp"

namespace hydro {
namespace web {

enum class WifiApplyStatus : uint8_t {
  kApplied = 0,
  kUnchanged,
  kRejected,
  kSaveFailed,
};

struct WifiResult {
  uint32_t sequence;
  WifiApplyStatus status;
  net::WifiValidationError error;
};

/// @brief Single-slot queue from HTTP task to the control loop for Wi-Fi changes.
class WifiSettingsMailbox final {
public:
  bool submit(const WifiSettingsForm& form, uint32_t& sequence) noexcept;
  bool take(WifiSettingsForm& form, uint32_t& sequence) noexcept;
  void publishResult(const WifiResult& result) noexcept;
  bool takeResult(uint32_t sequence, WifiResult& result) noexcept;

private:
  void lock() const noexcept;
  void unlock() const noexcept;

  mutable std::atomic<bool> _busy{false};
  bool _has_request = false;
  WifiSettingsForm _request{};
  uint32_t _request_sequence = 0;
  uint32_t _next_sequence = 1;
  bool _has_result = false;
  WifiResult _result{};
};

}  // namespace web
}  // namespace hydro