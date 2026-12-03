#include "hydro/sensors/temperature.hpp"
#include "test_framework.h"

namespace {

using hydro::sensors::decodeScratchpad;
using hydro::sensors::ds18b20Crc8;
using hydro::sensors::TempStatus;

/// @brief Собрать скрэтпад с верным CRC по первым восьми байтам.
void fillScratchpad(uint8_t* data, int16_t raw) {
  data[0] = static_cast<uint8_t>(static_cast<uint16_t>(raw) & 0xFFu);
  data[1] = static_cast<uint8_t>((static_cast<uint16_t>(raw) >> 8) & 0xFFu);
  data[2] = 0x4B;  // TH
  data[3] = 0x46;  // TL
  data[4] = 0x7F;  // конфигурация: 12 бит
  data[5] = 0xFF;
  data[6] = 0x0C;
  data[7] = 0x10;
  data[8] = ds18b20Crc8(data, 8);
}

/// @brief CRC эталонного скрэтпада из документации DS18B20 (+85 °C).
HYDRO_TEST(Scratchpad, crc8_matchesDatasheetVector) {
  // Датчик сразу после включения отдаёт +85 °C: 50 05 4B 46 7F FF 0C 10 1C.
  const uint8_t data[8] = {0x50, 0x05, 0x4B, 0x46, 0x7F, 0xFF, 0x0C, 0x10};
  HYDRO_CHECK_EQ(static_cast<int>(ds18b20Crc8(data, 8)), 0x1C);
}

/// @brief Скрэтпад +85 °C разбирается в 85,0 °C.
HYDRO_TEST(Scratchpad, powerOnValue_is85C) {
  uint8_t data[9] = {0x50, 0x05, 0x4B, 0x46, 0x7F, 0xFF, 0x0C, 0x10, 0x1C};
  int16_t out = 0;
  HYDRO_CHECK_EQ(static_cast<int>(decodeScratchpad(data, 9, out)),
                 static_cast<int>(TempStatus::kOk));
  HYDRO_CHECK_EQ(out, 850);
}

/// @brief CRC вместе с самим байтом CRC даёт ноль — стандартное свойство.
HYDRO_TEST(Scratchpad, crcOverWholeBlock_isZero) {
  uint8_t data[9] = {};
  fillScratchpad(data, 235);
  HYDRO_CHECK_EQ(static_cast<int>(ds18b20Crc8(data, 9)), 0);
}

/// @brief CRC пустого буфера равен нулю.
HYDRO_TEST(Scratchpad, crc8_ofNothing_isZero) {
  HYDRO_CHECK_EQ(static_cast<int>(ds18b20Crc8(nullptr, 0)), 0);
}

/// @brief Положительная температура разбирается в десятые доли.
HYDRO_TEST(Scratchpad, positiveTemperature_isDecoded) {
  uint8_t data[9] = {};
  fillScratchpad(data, 235 * 16 / 10);  // 23,5 °C при разрешении 1/16
  int16_t out = 0;
  HYDRO_CHECK_EQ(static_cast<int>(decodeScratchpad(data, 9, out)),
                 static_cast<int>(TempStatus::kOk));
  HYDRO_CHECK_EQ(out, 235);
}

/// @brief Отрицательная температура сохраняет знак.
HYDRO_TEST(Scratchpad, negativeTemperature_keepsSign) {
  uint8_t data[9] = {};
  fillScratchpad(data, static_cast<int16_t>(-55 * 16 / 10));  // −5,5 °C
  int16_t out = 0;
  HYDRO_CHECK_EQ(static_cast<int>(decodeScratchpad(data, 9, out)),
                 static_cast<int>(TempStatus::kOk));
  HYDRO_CHECK_EQ(out, -55);
}

/// @brief Ноль градусов — граничное значение.
HYDRO_TEST(Scratchpad, zero_isValid) {
  uint8_t data[9] = {};
  fillScratchpad(data, 0);
  int16_t out = 0;
  HYDRO_CHECK_EQ(static_cast<int>(decodeScratchpad(data, 9, out)),
                 static_cast<int>(TempStatus::kOk));
  HYDRO_CHECK_EQ(out, 0);
}

/// @brief Испорченный CRC — это отказ, а не измерение.
HYDRO_TEST(Scratchpad, badCrc_isRejected) {
  uint8_t data[9] = {};
  fillScratchpad(data, 200);
  data[8] = static_cast<uint8_t>(data[8] ^ 0x01u);
  int16_t out = 0;
  HYDRO_CHECK_EQ(static_cast<int>(decodeScratchpad(data, 9, out)),
                 static_cast<int>(TempStatus::kDisconnected));
}

/// @brief Короткий ответ (обрыв на шине) отвергается.
HYDRO_TEST(Scratchpad, shortRead_isRejected) {
  uint8_t data[9] = {};
  fillScratchpad(data, 200);
  int16_t out = 0;
  HYDRO_CHECK_EQ(static_cast<int>(decodeScratchpad(data, 8, out)),
                 static_cast<int>(TempStatus::kDisconnected));
}

/// @brief Нулевой указатель не приводит к чтению памяти.
HYDRO_TEST(Scratchpad, nullBuffer_isRejected) {
  int16_t out = 0;
  HYDRO_CHECK_EQ(static_cast<int>(decodeScratchpad(nullptr, 9, out)),
                 static_cast<int>(TempStatus::kDisconnected));
}

/// @brief Пустой скрэтпад (линия не отвечает) — это отказ, а не 0,0 °C.
HYDRO_TEST(Scratchpad, allZeros_isRejected) {
  // CRC-8 от восьми нулевых байт равен нулю и совпадает с нулевым девятым байтом:
  // без отдельной проверки пустая линия давала бы «достоверное» 0,0 °C
  // (проверено на плате 2026-11-22 при отсутствии подтяжки).
  uint8_t data[9] = {};
  int16_t out = 0;
  HYDRO_CHECK_EQ(static_cast<int>(decodeScratchpad(data, 9, out)),
                 static_cast<int>(TempStatus::kDisconnected));
}

/// @brief Неподтянутая линия читается единицами — тоже отказ.
HYDRO_TEST(Scratchpad, allOnes_isRejected) {
  uint8_t data[9];
  for (uint8_t index = 0; index < 9; ++index) {
    data[index] = 0xFF;
  }
  int16_t out = 0;
  HYDRO_CHECK_EQ(static_cast<int>(decodeScratchpad(data, 9, out)),
                 static_cast<int>(TempStatus::kDisconnected));
}

/// @brief Значение −127 °C из скрэтпада — сигнал отсутствия датчика.
HYDRO_TEST(Scratchpad, minus127_isDisconnected) {
  uint8_t data[9] = {};
  fillScratchpad(data, static_cast<int16_t>(-127 * 16));
  int16_t out = 0;
  HYDRO_CHECK_EQ(static_cast<int>(decodeScratchpad(data, 9, out)),
                 static_cast<int>(TempStatus::kDisconnected));
}

}  // namespace