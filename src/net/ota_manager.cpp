#include "hydro/net/ota_manager.hpp"

#include <Arduino.h>
#include <ArduinoOTA.h>

#include "hydro/core/firmware_version.hpp"

namespace hydro {
namespace net {
namespace {

/// @brief Порт OTA по UDP. Проверено: без явного setPort ArduinoOTA не отвечает.
constexpr uint16_t kOtaPort = 3232;

}  // namespace

bool OtaManager::begin(const char* hostname, const char* password) {
  if (_started) {
    return true;
  }

  ArduinoOTA.setPort(kOtaPort);
  ArduinoOTA.setHostname(hostname);
  ArduinoOTA.setPassword(password);
  // mDNS поднимает сам ArduinoOTA (имя <hostname>.local). Отдельный MDNS.begin()
  // приводит к повторной регистрации сервиса "arduino" и ошибке в логе.
  ArduinoOTA.setMdnsEnabled(true);
  ArduinoOTA.setRebootOnSuccess(true);

  ArduinoOTA.onStart([this]() {
    _updating = true;
    _progress = 0;
    logEvent(log::EventCode::kOtaStart);
    Serial.printf(F("[ota] update start, version %s\n"), kFirmwareVersion);
  });
  ArduinoOTA.onEnd([this]() {
    _updating = false;
    logEvent(log::EventCode::kOtaFinished);
    Serial.println(F("[ota] update finished, rebooting"));
  });
  ArduinoOTA.onProgress([this](unsigned int progress, unsigned int total) {
    if (total == 0) {
      return;
    }
    const uint8_t percent = static_cast<uint8_t>((progress * 100U) / total);
    if (percent != _progress) {
      _progress = percent;
      // Шаг 10 %: запись на каждый процент вытеснила бы всё RAM-кольцо.
      if (percent % 10U == 0U) {
        logEvent(log::EventCode::kOtaProgress, static_cast<int16_t>(percent));
      }
      Serial.printf(F("[ota] %u%%\n"), static_cast<unsigned>(percent));
    }
  });
  ArduinoOTA.onError([this](ota_error_t error) {
    _updating = false;
    logEvent(log::EventCode::kOtaError, static_cast<int16_t>(error));
    Serial.printf(F("[ota] error %u: "), static_cast<unsigned>(error));
    switch (error) {
      case OTA_AUTH_ERROR:
        Serial.println(F("auth failed"));
        break;
      case OTA_BEGIN_ERROR:
        Serial.println(F("begin failed"));
        break;
      case OTA_CONNECT_ERROR:
        Serial.println(F("connect failed"));
        break;
      case OTA_RECEIVE_ERROR:
        Serial.println(F("receive failed"));
        break;
      case OTA_END_ERROR:
        Serial.println(F("end failed"));
        break;
      default:
        Serial.println(F("unknown"));
        break;
    }
  });

  ArduinoOTA.begin();
  _started = true;
  Serial.printf(F("[ota] listening on udp %u, name %s.local\n"), static_cast<unsigned>(kOtaPort),
                hostname);
  return true;
}

void OtaManager::update() {
  if (_started) {
    ArduinoOTA.handle();
  }
}

void OtaManager::end() noexcept {
  if (!_started) {
    return;
  }
  ArduinoOTA.end();
  _started = false;
  _updating = false;
  _progress = 0;
}

void OtaManager::logEvent(log::EventCode code, int16_t value) noexcept {
  if (_journal != nullptr) {
    _journal->log(millis(), code, value);
  }
}

}  // namespace net
}  // namespace hydro