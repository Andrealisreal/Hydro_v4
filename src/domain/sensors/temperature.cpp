#include "hydro/sensors/temperature.hpp"

namespace hydro {
namespace sensors {
namespace {

/// @brief Перевод из градусов в десятые доли с округлением к ближайшему.
int16_t toDecicelsius(float celsius) noexcept {
  const float scaled = celsius * 10.0f;
  return static_cast<int16_t>(scaled >= 0.0f ? scaled + 0.5f : scaled - 0.5f);
}

}  // namespace

const char* toString(TempStatus status) noexcept {
  switch (status) {
    case TempStatus::kOk:
      return "ok";
    case TempStatus::kDisconnected:
      return "disconnected";
    case TempStatus::kOutOfRange:
      return "out of range";
    case TempStatus::kNoData:
      return "no data";
  }
  return "unknown";
}

TempStatus convertReading(float celsius, int16_t& out) noexcept {
  // Сравнение с сигнальным значением выполняем до округления: −127 °C —
  // это не температура, а сообщение драйвера об отсутствии датчика.
  if (celsius <= static_cast<float>(kDisconnectedTempC10) / 10.0f + 0.5f) {
    return TempStatus::kDisconnected;
  }

  const int16_t decicelsius = toDecicelsius(celsius);
  if (decicelsius < kMinValidTempC10 || decicelsius > kMaxValidTempC10) {
    return TempStatus::kOutOfRange;
  }

  out = decicelsius;
  return TempStatus::kOk;
}

TemperatureBus classifyBus(bool presence, uint8_t devices, bool line_high) noexcept {
  if (devices > 0) {
    return TemperatureBus::kOk;
  }
  if (presence) {
    return TemperatureBus::kNotEnumerated;
  }
  return line_high ? TemperatureBus::kNoPresence : TemperatureBus::kLineLow;
}

uint8_t ds18b20Crc8(const uint8_t* data, uint8_t length) noexcept {
  uint8_t crc = 0;
  for (uint8_t index = 0; index < length; ++index) {
    uint8_t byte = data[index];
    for (uint8_t bit = 0; bit < 8; ++bit) {
      const uint8_t mix = static_cast<uint8_t>((crc ^ byte) & 0x01u);
      crc = static_cast<uint8_t>(crc >> 1);
      if (mix != 0) {
        crc = static_cast<uint8_t>(crc ^ 0x8Cu);
      }
      byte = static_cast<uint8_t>(byte >> 1);
    }
  }
  return crc;
}

namespace {

/// @brief Есть ли в скрэтпаде данные вообще.
///
/// @details Пустая линия читается нулями, а CRC-8 от восьми нулевых байт равен
/// нулю и совпадает с нулевым девятым байтом: проверка суммы такое «измерение»
/// пропускает. Случай «все единицы» отвергается по той же причине: у настоящего
/// DS18B20 байт 5 всегда 0xFF, а байт 6 — 0x0C, поэтому целиком из 0xFF скрэтпад
/// состоять не может.
/// @param data Первые восемь байт скрэтпада.
/// @return false, если все байты одинаковы (0x00 или 0xFF).
bool hasScratchpadData(const uint8_t* data) noexcept {
  bool all_zero = true;
  bool all_ones = true;
  for (uint8_t index = 0; index < 8; ++index) {
    if (data[index] != 0x00) {
      all_zero = false;
    }
    if (data[index] != 0xFF) {
      all_ones = false;
    }
  }
  return !all_zero && !all_ones;
}

}  // namespace

TempStatus decodeScratchpad(const uint8_t* data, uint8_t length, int16_t& out) noexcept {
  if (data == nullptr || length < 9) {
    return TempStatus::kDisconnected;
  }
  if (!hasScratchpadData(data)) {
    // Проверять CRC бессмысленно: у пустого скрэтпада он сходится по построению.
    return TempStatus::kDisconnected;
  }
  if (ds18b20Crc8(data, 8) != data[8]) {
    // Случайные биты на «на грани» шине дают правдоподобные, но ложные значения.
    return TempStatus::kDisconnected;
  }
  // Значение знаковое, 1/16 °C; старший байт идёт первым в слове.
  const int16_t raw =
      static_cast<int16_t>((static_cast<uint16_t>(data[1]) << 8) | static_cast<uint16_t>(data[0]));
  return convertReading(static_cast<float>(raw) / 16.0f, out);
}

bool recoveryWorthTrying(LineState line, uint8_t devices, uint8_t attempts) noexcept {
  // Линия поднята — залипания нет, восстанавливать нечего.
  if (line != LineState::kHeldLow) {
    return false;
  }
  // Датчик уже виден: короткое замыкание сменилось нормальной работой.
  if (devices > 0) {
    return false;
  }
  return attempts < kMaxRecoveryAttempts;
}

const char* toString(TemperatureBus state) noexcept {
  switch (state) {
    case TemperatureBus::kOk:
      return "ok";
    case TemperatureBus::kNoPresence:
      return "no presence";
    case TemperatureBus::kNotEnumerated:
      return "not enumerated";
    case TemperatureBus::kLineLow:
      return "line held low";
  }
  return "unknown";
}

void TemperatureFilter::add(int16_t value_c10) noexcept {
  _samples[_next] = value_c10;
  _next = static_cast<uint8_t>((_next + 1) % kWindowSize);
  if (_count < kWindowSize) {
    ++_count;
  }
}

void TemperatureFilter::reset() noexcept {
  _count = 0;
  _next = 0;
}

int16_t TemperatureFilter::average() const noexcept {
  if (_count == 0) {
    return 0;
  }
  int32_t sum = 0;
  for (uint8_t i = 0; i < _count; ++i) {
    sum += _samples[i];
  }
  // Деление с округлением к ближайшему: иначе 22,4 °C показывалось бы как 22,3.
  const int32_t half = static_cast<int32_t>(_count) / 2;
  return static_cast<int16_t>((sum >= 0) ? (sum + half) / _count : (sum - half) / _count);
}

}  // namespace sensors
}  // namespace hydro