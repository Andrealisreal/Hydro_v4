#include "hydro/net/wifi_manager.hpp"

#include <WiFi.h>
#include <cstdio>
#include <cstring>

#include "hydro/net/wifi_backoff.hpp"

namespace hydro {
namespace net {
namespace {

bool reached(uint32_t now_ms, uint32_t deadline_ms) {
  return static_cast<int32_t>(now_ms - deadline_ms) >= 0;
}

}  // namespace

const char* toString(WifiState state) noexcept {
  switch (state) {
    case WifiState::kIdle:
      return "IDLE";
    case WifiState::kConnecting:
      return "CONNECTING";
    case WifiState::kConnected:
      return "CONNECTED";
    case WifiState::kBackoff:
      return "BACKOFF";
  }
  return "UNKNOWN";
}

void WifiManager::begin(const WifiSettings& settings, const char* hostname) {
  _profile_count = 0;
  _profile_index = 0;
  _attempt = 0;
  _failed_attempts = 0;
  _ever_connected = false;
  _hostname = hostname;
  for (uint8_t index = 0; index < settings.profile_count && index < kWifiMaxProfiles; ++index) {
    if (settings.profiles[index].ssid[0] == '\0') {
      continue;
    }
    _profiles[_profile_count++] = settings.profiles[index];
  }
  std::memcpy(_ap_password, settings.ap_password, sizeof(_ap_password));
  if (_ap_password[0] == '\0') {
    std::strncpy(_ap_password, kDefaultWifiApPassword, sizeof(_ap_password) - 1U);
  }
  const uint64_t mac = ESP.getEfuseMac();
  std::snprintf(_ap_ssid, sizeof(_ap_ssid), "Hydro-%02X%02X%02X",
                static_cast<unsigned>((mac >> 16U) & 0xFFU),
                static_cast<unsigned>((mac >> 8U) & 0xFFU), static_cast<unsigned>(mac & 0xFFU));
  if (_profile_count == 0) {
    startProvisioning(millis());
    return;
  }
  configureStation();
  startAttempt(millis());
}

void WifiManager::configureStation() {
  WiFi.persistent(false);
  WiFi.mode(WIFI_STA);
  if (_hostname != nullptr) {
    WiFi.setHostname(_hostname);
  }
  WiFi.setSleep(false);
}

void WifiManager::configureStationWithAccessPoint() {
  WiFi.persistent(false);
  WiFi.mode(WIFI_AP_STA);
  if (_hostname != nullptr) {
    WiFi.setHostname(_hostname);
  }
  WiFi.setSleep(false);
}

void WifiManager::startAccessPoint() {
  WiFi.mode(WIFI_AP_STA);
  const IPAddress address(192, 168, 4, 1);
  WiFi.softAPConfig(address, address, IPAddress(255, 255, 255, 0));
  WiFi.softAP(_ap_ssid, _ap_password);
  _dns.start(53, "*", address);
}

void WifiManager::stopAccessPoint() {
  _dns.stop();
  WiFi.softAPdisconnect(true);
}

void WifiManager::startProvisioning(uint32_t now_ms) {
  (void)now_ms;
  _provisioning = true;
  _state = WifiState::kIdle;
  _attempt = 0;
  _failed_attempts = 0;
  WiFi.disconnect(false, false);
  startAccessPoint();
}

void WifiManager::applySettings(const WifiSettings& settings, uint32_t now_ms) {
  const bool keep_access_point = _provisioning;
  if (!keep_access_point) {
    stopAccessPoint();
  }
  _provisioning = keep_access_point;
  _profile_count = 0;
  _profile_index = 0;
  _attempt = 0;
  _failed_attempts = 0;
  for (uint8_t index = 0; index < settings.profile_count && index < kWifiMaxProfiles; ++index) {
    if (settings.profiles[index].ssid[0] == '\0') {
      continue;
    }
    _profiles[_profile_count++] = settings.profiles[index];
  }
  std::memcpy(_ap_password, settings.ap_password, sizeof(_ap_password));
  if (_profile_count == 0) {
    startProvisioning(now_ms);
    return;
  }
  if (keep_access_point) {
    configureStationWithAccessPoint();
  } else {
    configureStation();
  }
  startAttempt(now_ms);
}

void WifiManager::update(uint32_t now_ms) {
  if (_provisioning) {
    _dns.processNextRequest();
    if (_state == WifiState::kIdle) {
      return;
    }
  }
  switch (_state) {
    case WifiState::kIdle:
      break;
    case WifiState::kConnecting:
      if (WiFi.status() == WL_CONNECTED) {
        onConnected();
      } else if (reached(now_ms, _attempt_started_ms + kConnectTimeoutMs)) {
        enterBackoff(now_ms);
      }
      break;
    case WifiState::kConnected:
      if (WiFi.status() != WL_CONNECTED) {
        _attempt = 0;
        enterBackoff(now_ms);
      }
      break;
    case WifiState::kBackoff:
      if (reached(now_ms, _backoff_deadline_ms)) {
        startAttempt(now_ms);
      }
      break;
  }
}

bool WifiManager::isConnected() const noexcept {
  return _state == WifiState::kConnected;
}

int32_t WifiManager::rssi() const noexcept {
  return isConnected() ? static_cast<int32_t>(WiFi.RSSI()) : 0;
}

const char* WifiManager::ipAddress() const noexcept {
  static char address[16] = {0};
  if (_provisioning) {
    return "192.168.4.1";
  }
  if (!isConnected()) {
    return "0.0.0.0";
  }
  const IPAddress ip = WiFi.localIP();
  std::snprintf(address, sizeof(address), "%u.%u.%u.%u", static_cast<unsigned>(ip[0]),
                static_cast<unsigned>(ip[1]), static_cast<unsigned>(ip[2]),
                static_cast<unsigned>(ip[3]));
  return address;
}

uint32_t WifiManager::backoffRemainingMs(uint32_t now_ms) const noexcept {
  if (_state != WifiState::kBackoff) {
    return 0;
  }
  const int32_t remaining = static_cast<int32_t>(_backoff_deadline_ms - now_ms);
  return remaining > 0 ? static_cast<uint32_t>(remaining) : 0;
}

void WifiManager::startAttempt(uint32_t now_ms) {
  ++_attempt;
  _attempt_started_ms = now_ms;
  _state = WifiState::kConnecting;
  if (_profile_count == 0) {
    return;
  }
  const WifiProfile& profile = _profiles[_profile_index];
  WiFi.begin(profile.ssid, profile.password[0] == '\0' ? nullptr : profile.password);
}

void WifiManager::enterBackoff(uint32_t now_ms) {
  WiFi.disconnect(false, false);
  _state = WifiState::kBackoff;
  _backoff_deadline_ms = now_ms + retryDelayMs(_attempt);
  _attempt_started_ms = now_ms;
  if (_profile_count > 1) {
    _profile_index = static_cast<uint8_t>((_profile_index + 1U) % _profile_count);
  }
  ++_failed_attempts;
  if (!_ever_connected && _failed_attempts >= _profile_count) {
    startProvisioning(now_ms);
  }
}

const char* WifiManager::currentSsid() const noexcept {
  if (_profile_count == 0 || _provisioning) {
    return "";
  }
  return _profiles[_profile_index].ssid;
}

void WifiManager::copyPublicState(WifiPublicState& out) const noexcept {
  std::memset(&out, 0, sizeof(out));
  out.provisioning = _provisioning;
  out.ap_password_is_default = std::strcmp(_ap_password, kDefaultWifiApPassword) == 0;
  out.profile_count = _profile_count;
  std::strncpy(out.ap_ssid, _ap_ssid, sizeof(out.ap_ssid) - 1U);
  for (uint8_t index = 0; index < _profile_count && index < kWifiMaxProfiles; ++index) {
    std::strncpy(out.profile_ssids[index], _profiles[index].ssid,
                 sizeof(out.profile_ssids[index]) - 1U);
  }
}

void WifiManager::onConnected() {
  _state = WifiState::kConnected;
  _attempt = 0;
  _failed_attempts = 0;
  _ever_connected = true;
  if (_provisioning) {
    stopAccessPoint();
    _provisioning = false;
  }
}

void WifiManager::suspend() noexcept {
  _suspended = true;
  _provisioning = false;
  stopAccessPoint();
  _state = WifiState::kIdle;
  _attempt = 0;
  WiFi.disconnect(true, false);
  WiFi.mode(WIFI_OFF);
}

void WifiManager::resume(uint32_t now_ms) {
  if (!_suspended) {
    return;
  }
  _suspended = false;
  configureStation();
  startAttempt(now_ms);
}

}  // namespace net
}  // namespace hydro