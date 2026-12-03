#include "hydro/app/boot_report.hpp"

#include <Arduino.h>

#include "hydro/core/firmware_version.hpp"

namespace hydro {
namespace app {
namespace {

/// @brief Текстовое имя причины сброса контроллера (esp_reset_reason_t).
const char* resetReasonName(esp_reset_reason_t reason) {
  switch (reason) {
    case ESP_RST_POWERON:
      return "power-on";
    case ESP_RST_EXT:
      return "external pin";
    case ESP_RST_SW:
      return "software";
    case ESP_RST_PANIC:
      return "panic";
    case ESP_RST_INT_WDT:
      return "interrupt watchdog";
    case ESP_RST_TASK_WDT:
      return "task watchdog";
    case ESP_RST_WDT:
      return "other watchdog";
    case ESP_RST_DEEPSLEEP:
      return "deep sleep wake";
    case ESP_RST_BROWNOUT:
      return "brownout";
    case ESP_RST_SDIO:
      return "sdio";
    case ESP_RST_UNKNOWN:
    default:
      return "unknown";
  }
}

}  // namespace

void printBootReport() {
  const esp_reset_reason_t reason = esp_reset_reason();

  Serial.println();
  Serial.println(F("========================================"));
  Serial.printf(F(" Hydro ESP32 firmware %s\n"), kFirmwareVersion);
  Serial.printf(F(" build %s\n"), kFirmwareBuildDate);
  Serial.println(F("========================================"));
  Serial.printf(F(" reset reason : %s (%d)\n"), resetReasonName(reason), static_cast<int>(reason));
  Serial.printf(F(" chip         : %s rev %u, %u core(s)\n"), ESP.getChipModel(),
                static_cast<unsigned>(ESP.getChipRevision()),
                static_cast<unsigned>(ESP.getChipCores()));
  Serial.printf(F(" cpu freq     : %u MHz\n"), static_cast<unsigned>(ESP.getCpuFreqMHz()));
  Serial.printf(F(" flash size   : %u bytes\n"), static_cast<unsigned>(ESP.getFlashChipSize()));
  Serial.printf(F(" sdk          : %s\n"), ESP.getSdkVersion());
  Serial.printf(F(" free heap    : %u bytes\n"), static_cast<unsigned>(ESP.getFreeHeap()));
  Serial.println(F("----------------------------------------"));
}

}  // namespace app
}  // namespace hydro