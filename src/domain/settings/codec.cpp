#include "hydro/settings/codec.hpp"

namespace hydro {
namespace settings {
namespace {

/// @brief Позиция чтения или записи внутри блока.
struct Cursor {
  uint8_t* data;  ///< Буфер записи; для чтения nullptr.
  size_t offset;  ///< Текущая позиция.
};

// Запись значений в порядке младшего байта вперёд: формат не зависит от
// порядка байтов платформы и от выравнивания полей структуры.

void putU8(Cursor& cursor, uint8_t value) noexcept {
  cursor.data[cursor.offset] = value;
  ++cursor.offset;
}

void putU16(Cursor& cursor, uint16_t value) noexcept {
  putU8(cursor, static_cast<uint8_t>(value & 0xFFu));
  putU8(cursor, static_cast<uint8_t>((value >> 8) & 0xFFu));
}

void putI16(Cursor& cursor, int16_t value) noexcept {
  putU16(cursor, static_cast<uint16_t>(value));
}

void putTime(Cursor& cursor, const TimeOfDay& time) noexcept {
  putU8(cursor, time.hour);
  putU8(cursor, time.minute);
}

uint8_t getU8(const uint8_t* data, size_t& offset) noexcept {
  const uint8_t value = data[offset];
  ++offset;
  return value;
}

uint16_t getU16(const uint8_t* data, size_t& offset) noexcept {
  const uint16_t low = getU8(data, offset);
  const uint16_t high = getU8(data, offset);
  return static_cast<uint16_t>(low | (high << 8));
}

int16_t getI16(const uint8_t* data, size_t& offset) noexcept {
  return static_cast<int16_t>(getU16(data, offset));
}

TimeOfDay getTime(const uint8_t* data, size_t& offset) noexcept {
  TimeOfDay time = {};
  time.hour = getU8(data, offset);
  time.minute = getU8(data, offset);
  return time;
}

void putU32(uint8_t* data, size_t offset, uint32_t value) noexcept {
  data[offset] = static_cast<uint8_t>(value & 0xFFu);
  data[offset + 1] = static_cast<uint8_t>((value >> 8) & 0xFFu);
  data[offset + 2] = static_cast<uint8_t>((value >> 16) & 0xFFu);
  data[offset + 3] = static_cast<uint8_t>((value >> 24) & 0xFFu);
}

uint32_t getU32(const uint8_t* data, size_t offset) noexcept {
  return static_cast<uint32_t>(data[offset]) | (static_cast<uint32_t>(data[offset + 1]) << 8) |
         (static_cast<uint32_t>(data[offset + 2]) << 16) |
         (static_cast<uint32_t>(data[offset + 3]) << 24);
}

}  // namespace

uint32_t crc32(const uint8_t* data, size_t length) noexcept {
  uint32_t crc = 0xFFFFFFFFu;
  for (size_t i = 0; i < length; ++i) {
    crc ^= data[i];
    for (uint8_t bit = 0; bit < 8; ++bit) {
      const uint32_t mask = static_cast<uint32_t>(-static_cast<int32_t>(crc & 1u));
      crc = (crc >> 1) ^ (0xEDB88320u & mask);
    }
  }
  return ~crc;
}
size_t encode(const Settings& settings, uint8_t* out, size_t capacity) noexcept {
  if (out == nullptr || capacity < kBlobSize) {
    return 0;
  }

  putU32(out, 0, kBlobMagic);
  out[4] = static_cast<uint8_t>(settings.schema_version & 0xFFu);
  out[5] = static_cast<uint8_t>((settings.schema_version >> 8) & 0xFFu);
  out[6] = static_cast<uint8_t>(kBlobPayloadSize & 0xFFu);
  out[7] = static_cast<uint8_t>((kBlobPayloadSize >> 8) & 0xFFu);

  Cursor cursor = {out, kBlobHeaderSize};
  putTime(cursor, settings.light_on);
  putTime(cursor, settings.light_off);
  putI16(cursor, settings.heater_setpoint_c10);
  putU16(cursor, settings.heater_hysteresis_c10);
  putU16(cursor, settings.heater_min_pause_s);
  putU16(cursor, settings.pump_pwm_level);
  putU16(cursor, settings.pump_pwm_freq_hz);
  putTime(cursor, settings.watering_window_start);
  putTime(cursor, settings.watering_window_end);
  for (uint8_t i = 0; i < kStageCount; ++i) {
    putU16(cursor, settings.stages[i].run_seconds);
    putU16(cursor, settings.stages[i].pause_minutes);
  }
  putU8(cursor, static_cast<uint8_t>(settings.stage_mode));
  putU8(cursor, settings.manual_stage);
  putU8(cursor, settings.stage1_days);
  putU8(cursor, settings.stage2_days);
  putU16(cursor, settings.grow_start_year);
  putU8(cursor, settings.grow_start_month);
  putU8(cursor, settings.grow_start_day);
  putU8(cursor, static_cast<uint8_t>(settings.fan_mode));
  putU16(cursor, settings.fan_day_on_s);
  putU16(cursor, settings.fan_day_off_s);
  putU16(cursor, settings.fan_night_on_s);
  putU16(cursor, settings.fan_night_off_s);
  putTime(cursor, settings.night_start);
  putTime(cursor, settings.night_end);
  putU8(cursor, static_cast<uint8_t>(settings.float_min_polarity));
  putU8(cursor, static_cast<uint8_t>(settings.float_max_polarity));
  putI16(cursor, settings.utc_offset_minutes);
  putI16(cursor, settings.air_temperature_min_c10);
  putI16(cursor, settings.air_temperature_max_c10);
  putU16(cursor, settings.humidity_min_centi_percent);
  putU16(cursor, settings.humidity_max_centi_percent);

  // Контрольная сумма покрывает заголовок и данные: подмена версии или длины
  // тоже обнаруживается.
  const uint32_t checksum = crc32(out, cursor.offset);
  putU32(out, cursor.offset, checksum);
  return cursor.offset + 4;
}

namespace {

/// @brief Разобрать блок схемы 3: одна полярность поплавков на оба датчика.
/// @details Поля совпадают с v4 вплоть до одного байта полярности. CRC здесь
/// уже проверен вызывающим кодом.
DecodeStatus decodeV3(const uint8_t* data, Settings& out) noexcept {
  Settings parsed = {};
  size_t offset = kBlobHeaderSize;
  parsed.schema_version = kSchemaVersion;  // после миграции блок живёт как v4
  parsed.light_on = getTime(data, offset);
  parsed.light_off = getTime(data, offset);
  parsed.heater_setpoint_c10 = getI16(data, offset);
  parsed.heater_hysteresis_c10 = getU16(data, offset);
  parsed.heater_min_pause_s = getU16(data, offset);
  parsed.pump_pwm_level = getU16(data, offset);
  parsed.pump_pwm_freq_hz = getU16(data, offset);
  parsed.watering_window_start = getTime(data, offset);
  parsed.watering_window_end = getTime(data, offset);
  for (uint8_t i = 0; i < kStageCount; ++i) {
    parsed.stages[i].run_seconds = getU16(data, offset);
    parsed.stages[i].pause_minutes = getU16(data, offset);
  }
  parsed.stage_mode = static_cast<StageMode>(getU8(data, offset));
  parsed.manual_stage = getU8(data, offset);
  parsed.stage1_days = getU8(data, offset);
  parsed.stage2_days = getU8(data, offset);
  parsed.grow_start_year = getU16(data, offset);
  parsed.grow_start_month = getU8(data, offset);
  parsed.grow_start_day = getU8(data, offset);
  parsed.fan_mode = static_cast<FanMode>(getU8(data, offset));
  parsed.fan_day_on_s = getU16(data, offset);
  parsed.fan_day_off_s = getU16(data, offset);
  parsed.fan_night_on_s = getU16(data, offset);
  parsed.fan_night_off_s = getU16(data, offset);
  parsed.night_start = getTime(data, offset);
  parsed.night_end = getTime(data, offset);
  const FloatPolarity legacy = static_cast<FloatPolarity>(getU8(data, offset));
  parsed.float_min_polarity = legacy;
  parsed.float_max_polarity = legacy;
  parsed.utc_offset_minutes = getI16(data, offset);
  parsed.air_temperature_min_c10 = kDefaults.air_temperature_min_c10;
  parsed.air_temperature_max_c10 = kDefaults.air_temperature_max_c10;
  parsed.humidity_min_centi_percent = kDefaults.humidity_min_centi_percent;
  parsed.humidity_max_centi_percent = kDefaults.humidity_max_centi_percent;

  out = parsed;
  return DecodeStatus::kOk;
}

}  // namespace

DecodeStatus decode(const uint8_t* data, size_t length, Settings& out) noexcept {
  if (data == nullptr || length < kBlobHeaderSize + 4) {
    return DecodeStatus::kTooShort;
  }
  if (getU32(data, 0) != kBlobMagic) {
    return DecodeStatus::kBadMagic;
  }
  const uint16_t version = static_cast<uint16_t>(data[4] | (data[5] << 8));
  // Миграция с предыдущей схемы (v3): блок короче на один байт, единственное
  // отличие — одна полярность поплавков вместо двух. Прежнее значение
  // копируется в оба поля (решение заказчика от 2026-11-20), остальные
  // настройки сохраняются как есть.
  const bool legacy = version == kSchemaVersion - 1 || version == kSchemaVersion - 2;
  if (!legacy && version != kSchemaVersion) {
    return DecodeStatus::kUnsupportedVersion;
  }
  const size_t payload_length = static_cast<size_t>(data[6]) | (static_cast<size_t>(data[7]) << 8);
  const size_t expected_payload =
      version == kSchemaVersion
          ? kBlobPayloadSize
          : (version == kSchemaVersion - 1 ? kBlobPayloadSize - 8 : kBlobPayloadSize - 9);
  if (payload_length != expected_payload || length < kBlobHeaderSize + payload_length + 4) {
    return DecodeStatus::kBadLength;
  }

  const size_t covered = kBlobHeaderSize + payload_length;
  if (crc32(data, covered) != getU32(data, covered)) {
    return DecodeStatus::kBadChecksum;
  }

  if (version == kSchemaVersion - 2) {
    return decodeV3(data, out);
  }

  Settings parsed = {};
  parsed.schema_version = version;
  size_t offset = kBlobHeaderSize;
  parsed.light_on = getTime(data, offset);
  parsed.light_off = getTime(data, offset);
  parsed.heater_setpoint_c10 = getI16(data, offset);
  parsed.heater_hysteresis_c10 = getU16(data, offset);
  parsed.heater_min_pause_s = getU16(data, offset);
  parsed.pump_pwm_level = getU16(data, offset);
  parsed.pump_pwm_freq_hz = getU16(data, offset);
  parsed.watering_window_start = getTime(data, offset);
  parsed.watering_window_end = getTime(data, offset);
  for (uint8_t i = 0; i < kStageCount; ++i) {
    parsed.stages[i].run_seconds = getU16(data, offset);
    parsed.stages[i].pause_minutes = getU16(data, offset);
  }
  parsed.stage_mode = static_cast<StageMode>(getU8(data, offset));
  parsed.manual_stage = getU8(data, offset);
  parsed.stage1_days = getU8(data, offset);
  parsed.stage2_days = getU8(data, offset);
  parsed.grow_start_year = getU16(data, offset);
  parsed.grow_start_month = getU8(data, offset);
  parsed.grow_start_day = getU8(data, offset);
  parsed.fan_mode = static_cast<FanMode>(getU8(data, offset));
  parsed.fan_day_on_s = getU16(data, offset);
  parsed.fan_day_off_s = getU16(data, offset);
  parsed.fan_night_on_s = getU16(data, offset);
  parsed.fan_night_off_s = getU16(data, offset);
  parsed.night_start = getTime(data, offset);
  parsed.night_end = getTime(data, offset);
  parsed.float_min_polarity = static_cast<FloatPolarity>(getU8(data, offset));
  parsed.float_max_polarity = static_cast<FloatPolarity>(getU8(data, offset));
  parsed.utc_offset_minutes = getI16(data, offset);
  if (version == kSchemaVersion) {
    parsed.air_temperature_min_c10 = getI16(data, offset);
    parsed.air_temperature_max_c10 = getI16(data, offset);
    parsed.humidity_min_centi_percent = getU16(data, offset);
    parsed.humidity_max_centi_percent = getU16(data, offset);
  } else {
    parsed.air_temperature_min_c10 = kDefaults.air_temperature_min_c10;
    parsed.air_temperature_max_c10 = kDefaults.air_temperature_max_c10;
    parsed.humidity_min_centi_percent = kDefaults.humidity_min_centi_percent;
    parsed.humidity_max_centi_percent = kDefaults.humidity_max_centi_percent;
  }

  out = parsed;
  return DecodeStatus::kOk;
}

}  // namespace settings
}  // namespace hydro