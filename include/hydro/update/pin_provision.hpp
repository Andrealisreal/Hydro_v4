#pragma once

#include <cstddef>
#include <cstdint>

#include "hydro/update/update_session.hpp"

namespace hydro {
namespace update {

/// @brief Длина префикса заводской команды provisioning PIN.
constexpr size_t kPinProvisionCommandPrefixLength = sizeof("SET_UPDATE_PIN ") - 1U;

/// @brief Максимальная длина строки заводской команды PIN с нулём.
constexpr size_t kPinProvisionLineCapacity = kPinProvisionCommandPrefixLength + kPinLength + 1U;

/// @brief Длина префикса команды смены PIN.
constexpr size_t kPinChangeCommandPrefixLength = sizeof("CHANGE_UPDATE_PIN ") - 1U;

/// @brief Максимальная длина строки команды смены PIN с нулём.
constexpr size_t kPinChangeLineCapacity =
    kPinChangeCommandPrefixLength + kPinLength + 1U + kPinLength + 1U;

/// @brief Размер общего Serial-буфера для обеих команд.
constexpr size_t kPinCommandLineCapacity = kPinProvisionLineCapacity > kPinChangeLineCapacity
                                               ? kPinProvisionLineCapacity
                                               : kPinChangeLineCapacity;

enum class PinProvisionParseStatus : uint8_t {
  kAccepted = 0,
  kInvalidFormat,
  kOutputTooSmall,
};

/// @brief Разобрать одноразовую команду задания локального update PIN.
/// @param line Строка без `CR`/`LF`.
/// @param length Длина строки без завершающего нуля.
/// @param out_pin Буфер для шести цифр PIN и завершающего нуля.
/// @param out_capacity Размер `out_pin`.
/// @return Результат разбора; открытый PIN не выводится и не журналируется.
[[nodiscard]] PinProvisionParseStatus parsePinProvisionCommand(const char* line, size_t length,
                                                               char* out_pin,
                                                               size_t out_capacity) noexcept;

/// @brief Разобрать команду смены уже заданного локального update PIN.
/// @param line Строка без `CR`/`LF`.
/// @param length Длина строки без завершающего нуля.
/// @param out_current_pin Буфер для текущего PIN и завершающего нуля.
/// @param current_capacity Размер `out_current_pin`.
/// @param out_new_pin Буфер для нового PIN и завершающего нуля.
/// @param new_capacity Размер `out_new_pin`.
/// @return Результат разбора; открытые PIN не выводятся и не журналируются.
[[nodiscard]] PinProvisionParseStatus parsePinChangeCommand(const char* line, size_t length,
                                                            char* out_current_pin,
                                                            size_t current_capacity,
                                                            char* out_new_pin,
                                                            size_t new_capacity) noexcept;

}  // namespace update
}  // namespace hydro