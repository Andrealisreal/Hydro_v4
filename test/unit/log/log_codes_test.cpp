#include "hydro/log/log_codes.hpp"

#include <string>

#include "test_framework.h"

using hydro::log::EventCode;
using hydro::log::eventName;
using hydro::log::hasValue;
using hydro::log::knownCodeCount;

HYDRO_TEST(LogCodes, EventName_known_code_returns_grouped_name) {
  HYDRO_CHECK_STREQ(eventName(EventCode::kPumpOn), "pump/on");
  HYDRO_CHECK_STREQ(eventName(EventCode::kPumpGates), "pump/gates");
  HYDRO_CHECK_STREQ(eventName(EventCode::kRelayVerify), "relay/verify");
  HYDRO_CHECK_STREQ(eventName(EventCode::kAlarmLowLevel), "alarm/low-level");
  HYDRO_CHECK_STREQ(eventName(EventCode::kWifiConnected), "wifi/connected");
}

HYDRO_TEST(LogCodes, EventName_unknown_code_returns_placeholder) {
  HYDRO_CHECK_STREQ(eventName(static_cast<EventCode>(0xFFFF)), "unknown");
  HYDRO_CHECK_STREQ(eventName(static_cast<EventCode>(0x0000)), "unknown");
}

HYDRO_TEST(LogCodes, HasValue_events_with_argument_reported) {
  HYDRO_CHECK(hasValue(EventCode::kPumpOn));
  HYDRO_CHECK(hasValue(EventCode::kWifiLost));
  HYDRO_CHECK(hasValue(EventCode::kI2cDeviceLost));
  HYDRO_CHECK(hasValue(EventCode::kOtaProgress));
  HYDRO_CHECK(hasValue(EventCode::kPumpGates));
  HYDRO_CHECK(hasValue(EventCode::kRelayApplyFailed));
}

HYDRO_TEST(LogCodes, HasValue_events_without_argument_reported) {
  HYDRO_CHECK(!hasValue(EventCode::kBoot));
  HYDRO_CHECK(!hasValue(EventCode::kAlarmLowLevel));
  HYDRO_CHECK(!hasValue(EventCode::kWifiConnected));
}

HYDRO_TEST(LogCodes, HasValue_unknown_code_has_no_argument) {
  HYDRO_CHECK(!hasValue(static_cast<EventCode>(0x0FFF)));
}

/// @brief РЎС‡С‘С‚С‡РёРєРё РґРёР°РіРЅРѕСЃС‚РёС‡РµСЃРєРѕРіРѕ РѕРїС‹С‚Р° РѕР±СЏР·Р°РЅС‹
/// РїРµС‡Р°С‚Р°С‚СЊ Р°СЂРіСѓРјРµРЅС‚.
///
/// @details РџСЂРѕРІРµСЂРµРЅРѕ РЅР° СЃС‚РµРЅРґРµ 2026-11-22: РєРѕРґС‹ Р±С‹Р»Рё Р·Р°РІРµРґРµРЅС‹
/// Р±РµР· Р°СЂРіСѓРјРµРЅС‚Р°, Рё РѕРїС‹С‚ Р·Р°РїРёСЃР°Р» РІ Р¶СѓСЂРЅР°Р» РЅСѓР»Рё РІРјРµСЃС‚Рѕ
/// С‡РёСЃРµР» вЂ” СЂРµР·СѓР»СЊС‚Р°С‚ РїСЂРѕРіРѕРЅР° РїРѕС‚РµСЂСЏР»СЃСЏ.
HYDRO_TEST(LogCodes, HasValue_diagCounters_reportArgument) {
  HYDRO_CHECK(hasValue(EventCode::kDiagReads));
  HYDRO_CHECK(hasValue(EventCode::kDiagHits));
  HYDRO_CHECK(hasValue(EventCode::kDiagResult));
  // РЎРѕР±С‹С‚РёСЏ-С„Р°РєС‚С‹ Р±РµР· С‡РёСЃР»Р°: РїРµС‡Р°С‚Р°С‚СЊ `=0` СЂСЏРґРѕРј СЃ РЅРёРјРё
  // Р±РµСЃСЃРјС‹СЃР»РµРЅРЅРѕ.
  HYDRO_CHECK(!hasValue(EventCode::kDiagWifiOff));
  HYDRO_CHECK(!hasValue(EventCode::kDiagWifiOn));
  HYDRO_CHECK(!hasValue(EventCode::kDiagDone));
}

HYDRO_TEST(LogCodes, KnownCodeCount_matches_catalog_size) {
  // Р§РёСЃР»Рѕ РєРѕРґРѕРІ РІ РєР°С‚Р°Р»РѕРіРµ: СЃС‚РѕР»СЊРєРѕ Р¶Рµ СЃС‚СЂРѕРє РѕР±СЏР·Р°РЅРѕ
  // Р±С‹С‚СЊ РІ С‚Р°Р±Р»РёС†Рµ РёРјС‘РЅ.
  HYDRO_CHECK_EQ(knownCodeCount(), 85);
}

HYDRO_TEST(LogCodes, EventName_every_known_code_has_unique_name) {
  // Р”СѓР±Р»СЊ РёРјРµРЅРё СЃРґРµР»Р°Р» Р±С‹ Р¶СѓСЂРЅР°Р» РЅРµС‡РёС‚Р°РµРјС‹Рј: РґРІРµ СЂР°Р·РЅС‹Рµ
  // РїСЂРёС‡РёРЅС‹ РІС‹РіР»СЏРґРµР»Рё Р±С‹ РѕРґРёРЅР°РєРѕРІРѕ. РџСЂРѕРІРµСЂСЏРµРј РїРѕРїР°СЂРЅРѕ,
  // РєР°С‚Р°Р»РѕРі РјР°Р»РµРЅСЊРєРёР№.
  for (uint16_t a = 0; a <= 0x1202; ++a) {
    const char* name_a = eventName(static_cast<EventCode>(a));
    if (name_a[0] == 'u' && name_a[1] == 'n') {
      continue;  // unknown: РєРѕРґ РЅРµ РёР· РєР°С‚Р°Р»РѕРіР°.
    }
    for (uint16_t b = static_cast<uint16_t>(a + 1); b <= 0x1202; ++b) {
      const char* name_b = eventName(static_cast<EventCode>(b));
      if (name_b[0] == 'u' && name_b[1] == 'n') {
        continue;
      }
      HYDRO_CHECK(std::string(name_a) != std::string(name_b));
    }
  }
}
