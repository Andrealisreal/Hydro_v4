#include "hydro/log/log_codes.hpp"

namespace hydro {
namespace log {
namespace {

struct Entry {
  EventCode code;
  const char* name;
  bool has_value;
};

/// Таблица — единственное место, где код получает имя. Порядок не важен:
/// поиск линейный, каталог маленький и вызывается только при выводе.
const Entry kEntries[] = {
    {EventCode::kBoot, "boot", false},
    {EventCode::kBootResetReason, "boot/reset", true},
    {EventCode::kBootReportFailed, "boot/report-failed", false},

    {EventCode::kPumpOn, "pump/on", true},
    {EventCode::kPumpOff, "pump/off", true},
    {EventCode::kPumpWindowOpen, "pump/window-open", false},
    {EventCode::kPumpWindowClose, "pump/window-close", false},
    {EventCode::kPumpDisabled, "pump/disabled", true},
    {EventCode::kPumpPause, "pump/pause", true},
    {EventCode::kPumpHold, "pump/hold", false},
    {EventCode::kPumpResume, "pump/resume", false},
    {EventCode::kPumpPhase, "pump/phase", true},
    {EventCode::kPumpGates, "pump/gates", true},
    {EventCode::kPumpConfigRun, "pump/config-run", true},
    {EventCode::kPumpConfigPause, "pump/config-pause", true},
    {EventCode::kPumpDemand, "pump/demand", true},
    {EventCode::kPumpApplied, "pump/applied", true},
    {EventCode::kPumpHeartbeat, "pump/heartbeat", true},

    {EventCode::kLightOn, "light/on", false},
    {EventCode::kLightOff, "light/off", false},

    {EventCode::kHeaterOn, "heater/on", false},
    {EventCode::kHeaterOff, "heater/off", false},
    {EventCode::kHeaterBlockedNoTemp, "heater/blocked-no-temp", false},

    {EventCode::kFanOn, "fan/on", false},
    {EventCode::kFanOff, "fan/off", false},

    {EventCode::kAlarmLowLevel, "alarm/low-level", false},
    {EventCode::kAlarmOverflowStart, "alarm/overflow-start", false},
    {EventCode::kAlarmOverflowEnd, "alarm/overflow-end", false},
    {EventCode::kAlarmCriticalI2c, "alarm/critical-i2c", false},
    {EventCode::kAlarmCriticalI2cCleared, "alarm/critical-i2c-cleared", false},
    {EventCode::kWarnTimeUnreliable, "warn/time-unreliable", false},
    {EventCode::kWarnTimeReliable, "warn/time-reliable", false},

    {EventCode::kTimeRtcMissing, "time/rtc-missing", true},
    {EventCode::kTimeReadFailed, "time/read-failed", false},
    {EventCode::kTimeSynced, "time/synced", true},
    {EventCode::kTimeSuspect, "time/suspect", true},
    {EventCode::kTimeNetworkFallback, "time/network-fallback", true},

    {EventCode::kI2cDeviceLost, "i2c/lost", true},
    {EventCode::kI2cDeviceFound, "i2c/found", true},

    {EventCode::kSettingsLoaded, "settings/loaded", true},
    {EventCode::kSettingsDefaults, "settings/defaults", false},
    {EventCode::kSettingsCorrupted, "settings/corrupted", false},
    {EventCode::kSettingsSaved, "settings/saved", false},
    {EventCode::kSettingsSaveFailed, "settings/save-failed", false},
    {EventCode::kSettingsFieldRejected, "settings/field-rejected", true},
    {EventCode::kSettingsUnchanged, "settings/unchanged", false},

    {EventCode::kWifiConnecting, "wifi/connecting", true},
    {EventCode::kWifiConnected, "wifi/connected", false},
    {EventCode::kWifiLost, "wifi/lost", true},
    {EventCode::kWifiBackoff, "wifi/backoff", true},
    {EventCode::kWifiNoProfiles, "wifi/no-profiles", false},

    {EventCode::kStageChanged, "auto/stage", true},

    {EventCode::kWebStarted, "web/started", true},
    {EventCode::kWebStartFailed, "web/start-failed", false},

    {EventCode::kServiceStarted, "service/started", false},
    {EventCode::kServiceExited, "service/exited", false},
    {EventCode::kServiceExpired, "service/expired", false},
    {EventCode::kServiceAllOff, "service/all-off", false},
    {EventCode::kServiceOn, "service/on", true},
    {EventCode::kServiceOff, "service/off", true},
    {EventCode::kServiceDenied, "service/denied", true},
    {EventCode::kServiceReboot, "service/reboot", false},
    {EventCode::kServiceManualWatering, "service/manual-watering", true},

    {EventCode::kFsMounted, "fs/mounted", false},
    {EventCode::kFsMountFailed, "fs/mount-failed", false},
    {EventCode::kLogFileRotated, "log/rotated", true},

    {EventCode::kOtaStart, "ota/start", false},
    {EventCode::kOtaProgress, "ota/progress", true},
    {EventCode::kOtaFinished, "ota/finished", false},
    {EventCode::kOtaError, "ota/error", true},

    {EventCode::kTemperatureLost, "temperature/lost", true},
    {EventCode::kTemperatureFound, "temperature/found", false},
    {EventCode::kDiagWifiOff, "diag/wifi-off", false},
    {EventCode::kDiagWifiOn, "diag/wifi-on", false},
    {EventCode::kDiagReads, "diag/reads", true},
    {EventCode::kDiagHits, "diag/hits", true},
    {EventCode::kDiagResult, "diag/result", true},
    {EventCode::kDiagDone, "diag/done", false},

    {EventCode::kRelayApplyFailed, "relay/apply-failed", true},
    {EventCode::kRelayApplyRecovered, "relay/apply-recovered", false},
    {EventCode::kRelayVerify, "relay/verify", true},

    {EventCode::kBootValidationStarted, "boot-validation/started", false},
    {EventCode::kBootValidationValidated, "boot-validation/validated", false},
    {EventCode::kBootValidationRollbackRequested, "boot-validation/rollback", true},
    {EventCode::kBootValidationFailed, "boot-validation/failed", true},
};

constexpr uint16_t kEntryCount = sizeof(kEntries) / sizeof(kEntries[0]);

const Entry* find(EventCode code) noexcept {
  for (uint16_t i = 0; i < kEntryCount; ++i) {
    if (kEntries[i].code == code) {
      return &kEntries[i];
    }
  }
  return nullptr;
}

}  // namespace

const char* eventName(EventCode code) noexcept {
  const Entry* entry = find(code);
  return entry != nullptr ? entry->name : "unknown";
}

bool hasValue(EventCode code) noexcept {
  const Entry* entry = find(code);
  return entry != nullptr && entry->has_value;
}

uint16_t knownCodeCount() noexcept {
  return kEntryCount;
}

}  // namespace log
}  // namespace hydro