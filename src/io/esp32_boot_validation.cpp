#include "hydro/io/esp32_boot_validation.hpp"

#include <esp_ota_ops.h>

namespace hydro {
namespace io {

bool Esp32BootValidationPort::rollbackAvailable() const noexcept {
#if defined(CONFIG_BOOTLOADER_APP_ROLLBACK_ENABLE) && CONFIG_BOOTLOADER_APP_ROLLBACK_ENABLE
  return true;
#else
  return false;
#endif
}

bool Esp32BootValidationPort::pendingVerify() const noexcept {
#if defined(CONFIG_BOOTLOADER_APP_ROLLBACK_ENABLE) && CONFIG_BOOTLOADER_APP_ROLLBACK_ENABLE
  const esp_partition_t* running = esp_ota_get_running_partition();
  esp_ota_img_states_t state = ESP_OTA_IMG_UNDEFINED;
  return running != nullptr && esp_ota_get_state_partition(running, &state) == ESP_OK &&
         state == ESP_OTA_IMG_PENDING_VERIFY;
#else
  return false;
#endif
}

bool Esp32BootValidationPort::markValid() noexcept {
#if defined(CONFIG_BOOTLOADER_APP_ROLLBACK_ENABLE) && CONFIG_BOOTLOADER_APP_ROLLBACK_ENABLE
  return esp_ota_mark_app_valid_cancel_rollback() == ESP_OK;
#else
  return false;
#endif
}

bool Esp32BootValidationPort::rollbackAndReboot() noexcept {
#if defined(CONFIG_BOOTLOADER_APP_ROLLBACK_ENABLE) && CONFIG_BOOTLOADER_APP_ROLLBACK_ENABLE
  return esp_ota_mark_app_invalid_rollback_and_reboot() == ESP_OK;
#else
  return false;
#endif
}

}  // namespace io
}  // namespace hydro