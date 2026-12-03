#include "hydro/update/pin_provision.hpp"

#include <cstring>

namespace hydro {
namespace update {

PinProvisionParseStatus parsePinProvisionCommand(const char* line, size_t length, char* out_pin,
                                                 size_t out_capacity) noexcept {
  if (out_pin == nullptr || out_capacity < kPinLength + 1U) {
    return PinProvisionParseStatus::kOutputTooSmall;
  }
  if (line == nullptr || length != kPinProvisionLineCapacity - 1U ||
      std::memcmp(line, "SET_UPDATE_PIN ", kPinProvisionCommandPrefixLength) != 0) {
    return PinProvisionParseStatus::kInvalidFormat;
  }
  for (size_t index = 0; index < kPinLength; ++index) {
    const char value = line[kPinProvisionCommandPrefixLength + index];
    if (value < '0' || value > '9') {
      return PinProvisionParseStatus::kInvalidFormat;
    }
    out_pin[index] = value;
  }
  out_pin[kPinLength] = '\0';
  return PinProvisionParseStatus::kAccepted;
}

PinProvisionParseStatus parsePinChangeCommand(const char* line, size_t length,
                                              char* out_current_pin, size_t current_capacity,
                                              char* out_new_pin, size_t new_capacity) noexcept {
  if (out_current_pin == nullptr || current_capacity < kPinLength + 1U || out_new_pin == nullptr ||
      new_capacity < kPinLength + 1U) {
    return PinProvisionParseStatus::kOutputTooSmall;
  }
  if (line == nullptr || length != kPinChangeLineCapacity - 1U ||
      std::memcmp(line, "CHANGE_UPDATE_PIN ", kPinChangeCommandPrefixLength) != 0 ||
      line[kPinChangeCommandPrefixLength + kPinLength] != ' ') {
    return PinProvisionParseStatus::kInvalidFormat;
  }
  for (size_t index = 0; index < kPinLength; ++index) {
    const char current = line[kPinChangeCommandPrefixLength + index];
    const char replacement = line[kPinChangeCommandPrefixLength + kPinLength + 1U + index];
    if (current < '0' || current > '9' || replacement < '0' || replacement > '9') {
      return PinProvisionParseStatus::kInvalidFormat;
    }
    out_current_pin[index] = current;
    out_new_pin[index] = replacement;
  }
  out_current_pin[kPinLength] = '\0';
  out_new_pin[kPinLength] = '\0';
  return PinProvisionParseStatus::kAccepted;
}

}  // namespace update
}  // namespace hydro