#include <cstring>

#include "hydro/settings/codec.hpp"
#include "test_framework.h"

namespace {

using hydro::settings::decode;
using hydro::settings::DecodeStatus;
using hydro::settings::encode;
using hydro::settings::kBlobCapacity;
using hydro::settings::kBlobSize;
using hydro::settings::kDefaults;
using hydro::settings::Settings;

/// @brief Порча контрольной суммы обнаруживается.
HYDRO_TEST(SettingsCodecIntegrity, decodeCorruptedChecksum_rejected) {
  uint8_t buffer[kBlobCapacity] = {};
  const size_t length = encode(kDefaults, buffer, kBlobCapacity);
  buffer[length - 1] = static_cast<uint8_t>(buffer[length - 1] ^ 0xFFu);
  Settings restored = kDefaults;
  HYDRO_CHECK_EQ(static_cast<int>(decode(buffer, length, restored)),
                 static_cast<int>(DecodeStatus::kBadChecksum));
}

/// @brief Несовпадение заявленной длины блока отвергается.
HYDRO_TEST(SettingsCodecIntegrity, decodeBadLength_rejected) {
  uint8_t buffer[kBlobCapacity] = {};
  const size_t length = encode(kDefaults, buffer, kBlobCapacity);
  buffer[6] = static_cast<uint8_t>(buffer[6] + 1);
  Settings restored = kDefaults;
  HYDRO_CHECK_EQ(static_cast<int>(decode(buffer, length, restored)),
                 static_cast<int>(DecodeStatus::kBadLength));
}

/// @brief Обрезанный блок отвергается.
HYDRO_TEST(SettingsCodecIntegrity, decodeTruncatedBlock_rejected) {
  uint8_t buffer[kBlobCapacity] = {};
  const size_t length = encode(kDefaults, buffer, kBlobCapacity);
  Settings restored = kDefaults;
  const DecodeStatus status = decode(buffer, length - 1, restored);
  HYDRO_CHECK(status != DecodeStatus::kOk);
}

/// @brief При ошибке разбора целевой набор не изменяется.
HYDRO_TEST(SettingsCodecIntegrity, decodeFailure_leavesOutputUntouched) {
  uint8_t buffer[kBlobCapacity] = {};
  const size_t length = encode(kDefaults, buffer, kBlobCapacity);
  buffer[0] = 0;

  Settings restored = kDefaults;
  restored.heater_setpoint_c10 = 333;
  decode(buffer, length, restored);
  HYDRO_CHECK_EQ(restored.heater_setpoint_c10, 333);
}

/// @brief Малый буфер не даёт записать блок.
HYDRO_TEST(SettingsCodecIntegrity, encodeBufferTooSmall_returnsZero) {
  uint8_t buffer[kBlobSize];
  HYDRO_CHECK_EQ(encode(kDefaults, buffer, kBlobSize - 1), 0);
}

/// @brief Кодирование детерминировано: байты выравнивания не участвуют.
HYDRO_TEST(SettingsCodecIntegrity, encode_isDeterministic) {
  uint8_t first[kBlobCapacity] = {};
  uint8_t second[kBlobCapacity] = {};

  Settings first_settings = kDefaults;
  first_settings.pump_pwm_level = 777;
  Settings second_settings = kDefaults;
  second_settings.pump_pwm_level = 777;

  const size_t first_length = encode(first_settings, first, kBlobCapacity);
  const size_t second_length = encode(second_settings, second, kBlobCapacity);

  HYDRO_CHECK_EQ(first_length, second_length);
  HYDRO_CHECK_EQ(std::memcmp(first, second, first_length), 0);
}

/// @brief CRC-32 совпадает с эталонным значением для строки "123456789".
HYDRO_TEST(SettingsCodecIntegrity, crc32_matchesReferenceVector) {
  const uint8_t data[] = {'1', '2', '3', '4', '5', '6', '7', '8', '9'};
  HYDRO_CHECK_EQ(hydro::settings::crc32(data, sizeof(data)), 0xCBF43926u);
}

/// @brief Разные наборы дают разные блоки.
HYDRO_TEST(SettingsCodecIntegrity, differentSettings_produceDifferentBlocks) {
  uint8_t first[kBlobCapacity] = {};
  uint8_t second[kBlobCapacity] = {};

  Settings changed = kDefaults;
  changed.heater_setpoint_c10 = 221;

  const size_t first_length = encode(kDefaults, first, kBlobCapacity);
  const size_t second_length = encode(changed, second, kBlobCapacity);

  HYDRO_CHECK_EQ(first_length, second_length);
  HYDRO_CHECK(std::memcmp(first, second, first_length) != 0);
}

}  // namespace