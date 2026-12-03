#pragma once

#include "hydro/update/boot_validation.hpp"

namespace hydro {
namespace io {

/// @brief ESP32 OTA bootloader adapter used by boot validation.
class Esp32BootValidationPort final : public update::BootValidationPort {
public:
  /// @brief Whether this firmware was built with ESP-IDF rollback support.
  [[nodiscard]] bool rollbackAvailable() const noexcept;

  [[nodiscard]] bool pendingVerify() const noexcept override;
  [[nodiscard]] bool markValid() noexcept override;
  [[nodiscard]] bool rollbackAndReboot() noexcept override;
};

}  // namespace io
}  // namespace hydro