#pragma once

#include <cstddef>
#include <cstdint>

#include "hydro/settings/settings.hpp"

namespace hydro {
namespace settings {

/// @brief Маркер блока настроек: «HYDS» в little-endian.
constexpr uint32_t kBlobMagic = 0x53445948u;

/// @brief Размер заголовка: магия (4) + версия схемы (2) + длина данных (2).
constexpr size_t kBlobHeaderSize = 8;

/// @brief Размер полезной нагрузки формата.
constexpr size_t kBlobPayloadSize = 63;

/// @brief Полный размер блока: заголовок + данные + контрольная сумма.
constexpr size_t kBlobSize = kBlobHeaderSize + kBlobPayloadSize + 4;

/// @brief Буфер под блок настроек с запасом под будущие версии схемы.
constexpr size_t kBlobCapacity = 96;

/// @brief Исход разбора блока настроек.
enum class DecodeStatus : uint8_t {
  kOk = 0,              ///< Блок разобран, поля заполнены.
  kTooShort,            ///< Буфер короче заголовка.
  kBadMagic,            ///< Маркер не совпал: это не наш блок.
  kUnsupportedVersion,  ///< Версия схемы не поддерживается.
  kBadLength,           ///< Длина данных не совпадает с ожидаемой.
  kBadChecksum,         ///< Контрольная сумма не совпала.
};

/// @brief CRC-32 (полином 0xEDB88320, как в zlib).
/// @param data Байты.
/// @param length Число байт.
/// @return Контрольная сумма.
[[nodiscard]] uint32_t crc32(const uint8_t* data, size_t length) noexcept;

/// @brief Сериализовать настройки в блок.
///
/// @details Поля записываются явно, поле за полем. Копирование структуры
/// целиком недопустимо: байты выравнивания содержат мусор, из-за чего
/// контрольная сумма менялась бы при одинаковых значениях и запись
/// выполнялась бы на каждом старте.
///
/// @param settings Исходный набор.
/// @param out Буфер приёма.
/// @param capacity Размер буфера.
/// @return Длина записанного блока либо 0, если буфер мал.
[[nodiscard]] size_t encode(const Settings& settings, uint8_t* out, size_t capacity) noexcept;

/// @brief Разобрать блок настроек.
/// @param data Байты блока.
/// @param length Длина блока.
/// @param out Набор для заполнения; при ошибке не изменяется.
/// @return Исход разбора.
[[nodiscard]] DecodeStatus decode(const uint8_t* data, size_t length, Settings& out) noexcept;

}  // namespace settings
}  // namespace hydro