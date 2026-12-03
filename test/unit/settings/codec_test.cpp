#include "hydro/settings/codec.hpp"

#include <cstring>

#include "test_framework.h"

namespace {

using hydro::settings::decode;
using hydro::settings::DecodeStatus;
using hydro::settings::encode;
using hydro::settings::kBlobCapacity;
using hydro::settings::kBlobSize;
using hydro::settings::kDefaults;
using hydro::settings::Settings;

/// @brief Записать набор в буфер.
size_t encodeInto(const Settings& settings, uint8_t* buffer) {
  return encode(settings, buffer, kBlobCapacity);
}

/// @brief Набор по умолчанию кодируется в блок ожидаемого размера.
HYDRO_TEST(SettingsCodec, encode_returnsExpectedSize) {
  uint8_t buffer[kBlobCapacity] = {};
  HYDRO_CHECK_EQ(encodeInto(kDefaults, buffer), kBlobSize);
}

/// @brief Запись и чтение возвращают тот же набор.
HYDRO_TEST(SettingsCodec, roundTrip_restoresAllFields) {
  Settings source = kDefaults;
  source.light_on = {5, 45};
  source.light_off = {23, 15};
  source.heater_setpoint_c10 = 253;
  source.heater_hysteresis_c10 = 7;
  source.heater_min_pause_s = 120;
  source.pump_pwm_level = 1234;
  source.pump_pwm_freq_hz = 2500;
  source.watering_window_start = {23, 30};
  source.watering_window_end = {4, 30};
  source.stages[0] = {7, 15};
  source.stages[1] = {9, 30};
  source.stages[2] = {11, 45};
  source.stage_mode = hydro::settings::StageMode::kCalendar;
  source.manual_stage = 2;
  source.stage1_days = 5;
  source.stage2_days = 25;
  source.grow_start_year = 2027;
  source.grow_start_month = 3;
  source.grow_start_day = 14;
  source.fan_mode = hydro::settings::FanMode::kAlways;
  source.fan_day_on_s = 120;
  source.fan_day_off_s = 240;
  source.fan_night_on_s = 30;
  source.fan_night_off_s = 900;
  source.night_start = {21, 45};
  source.night_end = {6, 15};
  source.float_min_polarity = hydro::settings::FloatPolarity::kActiveHigh;
  source.float_max_polarity = hydro::settings::FloatPolarity::kActiveHigh;

  uint8_t buffer[kBlobCapacity] = {};
  const size_t length = encodeInto(source, buffer);
  HYDRO_CHECK(length > 0);

  Settings restored = kDefaults;
  HYDRO_CHECK_EQ(static_cast<int>(decode(buffer, length, restored)),
                 static_cast<int>(DecodeStatus::kOk));
  HYDRO_CHECK(restored == source);
}

/// @brief Блок короче заголовка не читается.
HYDRO_TEST(SettingsCodec, decodeTooShort_rejected) {
  uint8_t buffer[kBlobCapacity] = {};
  Settings restored = kDefaults;
  HYDRO_CHECK_EQ(static_cast<int>(decode(buffer, 4, restored)),
                 static_cast<int>(DecodeStatus::kTooShort));
}

/// @brief Чужой маркер распознаётся как посторонние данные.
HYDRO_TEST(SettingsCodec, decodeBadMagic_rejected) {
  uint8_t buffer[kBlobCapacity] = {};
  const size_t length = encodeInto(kDefaults, buffer);
  buffer[0] = static_cast<uint8_t>(buffer[0] ^ 0xFFu);
  Settings restored = kDefaults;
  HYDRO_CHECK_EQ(static_cast<int>(decode(buffer, length, restored)),
                 static_cast<int>(DecodeStatus::kBadMagic));
}

/// @brief Чужая версия схемы не разбирается.
HYDRO_TEST(SettingsCodec, decodeUnsupportedVersion_rejected) {
  uint8_t buffer[kBlobCapacity] = {};
  const size_t length = encodeInto(kDefaults, buffer);
  buffer[4] = 42;
  Settings restored = kDefaults;
  HYDRO_CHECK_EQ(static_cast<int>(decode(buffer, length, restored)),
                 static_cast<int>(DecodeStatus::kUnsupportedVersion));
}

/// @brief Порча одного байта данных обнаруживается контрольной суммой.
HYDRO_TEST(SettingsCodec, decodeCorruptedPayload_rejected) {
  uint8_t buffer[kBlobCapacity] = {};
  const size_t length = encodeInto(kDefaults, buffer);
  buffer[12] = static_cast<uint8_t>(buffer[12] ^ 0x01u);
  Settings restored = kDefaults;
  HYDRO_CHECK_EQ(static_cast<int>(decode(buffer, length, restored)),
                 static_cast<int>(DecodeStatus::kBadChecksum));
}

/// @brief Блок схемы 3 читается: полярность копируется в оба поплавка.
HYDRO_TEST(SettingsCodec, decodeV3_copiesPolarityToBothFloats) {
  Settings source = kDefaults;
  source.float_min_polarity = hydro::settings::FloatPolarity::kActiveHigh;
  source.float_max_polarity = hydro::settings::FloatPolarity::kActiveHigh;
  source.utc_offset_minutes = 180;
  source.pump_pwm_freq_hz = 5000;

  uint8_t v4[kBlobCapacity] = {};
  const size_t v4_size = encodeInto(source, v4);
  HYDRO_CHECK_EQ(v4_size, kBlobSize);

  // Пересобираем блок как схему 3: у него на один байт меньше — полярность
  // одна на оба поплавка, а смещение UTC сдвинуто на байт назад.
  const size_t payload = hydro::settings::kBlobPayloadSize - 9;
  const size_t body = payload - 3;  // поля до полярности
  const size_t base = hydro::settings::kBlobHeaderSize;
  uint8_t v3[kBlobCapacity] = {};
  std::memcpy(v3, v4, hydro::settings::kBlobHeaderSize);
  v3[4] = 3;
  v3[5] = 0;
  v3[6] = static_cast<uint8_t>(payload);
  v3[7] = 0;
  std::memcpy(v3 + base, v4 + base, body);
  v3[base + body] = v4[base + body];          // одна полярность
  v3[base + body + 1] = v4[base + body + 2];  // UTC: младший байт
  v3[base + body + 2] = v4[base + body + 3];  // UTC: старший байт
  const size_t covered = base + payload;
  const uint32_t checksum = hydro::settings::crc32(v3, covered);
  v3[covered] = static_cast<uint8_t>(checksum & 0xFFu);
  v3[covered + 1] = static_cast<uint8_t>((checksum >> 8) & 0xFFu);
  v3[covered + 2] = static_cast<uint8_t>((checksum >> 16) & 0xFFu);
  v3[covered + 3] = static_cast<uint8_t>((checksum >> 24) & 0xFFu);

  Settings restored = {};
  HYDRO_CHECK_EQ(static_cast<int>(decode(v3, covered + 4, restored)),
                 static_cast<int>(DecodeStatus::kOk));
  HYDRO_CHECK_EQ(static_cast<int>(restored.float_min_polarity),
                 static_cast<int>(hydro::settings::FloatPolarity::kActiveHigh));
  HYDRO_CHECK_EQ(static_cast<int>(restored.float_max_polarity),
                 static_cast<int>(hydro::settings::FloatPolarity::kActiveHigh));
  HYDRO_CHECK_EQ(restored.utc_offset_minutes, 180);
  HYDRO_CHECK_EQ(restored.pump_pwm_freq_hz, 5000);
  HYDRO_CHECK_EQ(restored.schema_version, hydro::settings::kSchemaVersion);
}

}  // namespace