#include "hydro/update/pin_provision.hpp"

#include <cstring>

#include "test_framework.h"

HYDRO_TEST(UpdatePinProvision, acceptsExactSixDigitCommand) {
  const char command[] = "SET_UPDATE_PIN 483920";
  char pin[hydro::update::kPinLength + 1U] = {};

  HYDRO_CHECK_EQ(
      hydro::update::parsePinProvisionCommand(command, std::strlen(command), pin, sizeof(pin)),
      hydro::update::PinProvisionParseStatus::kAccepted);
  HYDRO_CHECK_STREQ(pin, "483920");
}

HYDRO_TEST(UpdatePinProvision, rejectsWrongPrefixAndNonDigits) {
  const char wrong_prefix[] = "SET_PIN 483920";
  const char non_digits[] = "SET_UPDATE_PIN 48392a";
  char pin[hydro::update::kPinLength + 1U] = {};

  HYDRO_CHECK_EQ(hydro::update::parsePinProvisionCommand(wrong_prefix, std::strlen(wrong_prefix),
                                                         pin, sizeof(pin)),
                 hydro::update::PinProvisionParseStatus::kInvalidFormat);
  HYDRO_CHECK_EQ(hydro::update::parsePinProvisionCommand(non_digits, std::strlen(non_digits), pin,
                                                         sizeof(pin)),
                 hydro::update::PinProvisionParseStatus::kInvalidFormat);
}

HYDRO_TEST(UpdatePinProvision, rejectsTruncatedExtendedAndSmallOutput) {
  const char truncated[] = "SET_UPDATE_PIN 48392";
  const char extended[] = "SET_UPDATE_PIN 4839200";
  char pin[hydro::update::kPinLength + 1U] = {};

  HYDRO_CHECK_EQ(
      hydro::update::parsePinProvisionCommand(truncated, std::strlen(truncated), pin, sizeof(pin)),
      hydro::update::PinProvisionParseStatus::kInvalidFormat);
  HYDRO_CHECK_EQ(
      hydro::update::parsePinProvisionCommand(extended, std::strlen(extended), pin, sizeof(pin)),
      hydro::update::PinProvisionParseStatus::kInvalidFormat);
  HYDRO_CHECK_EQ(hydro::update::parsePinProvisionCommand(
                     "SET_UPDATE_PIN 483920", hydro::update::kPinProvisionLineCapacity - 1U, pin,
                     hydro::update::kPinLength),
                 hydro::update::PinProvisionParseStatus::kOutputTooSmall);
}

HYDRO_TEST(UpdatePinProvision, acceptsChangeCommandWithTwoPins) {
  const char command[] = "CHANGE_UPDATE_PIN 483920 902384";
  char current_pin[hydro::update::kPinLength + 1U] = {};
  char new_pin[hydro::update::kPinLength + 1U] = {};

  HYDRO_CHECK_EQ(
      hydro::update::parsePinChangeCommand(command, std::strlen(command), current_pin,
                                           sizeof(current_pin), new_pin, sizeof(new_pin)),
      hydro::update::PinProvisionParseStatus::kAccepted);
  HYDRO_CHECK_STREQ(current_pin, "483920");
  HYDRO_CHECK_STREQ(new_pin, "902384");
}

HYDRO_TEST(UpdatePinProvision, rejectsMalformedChangeCommand) {
  const char missing_separator[] = "CHANGE_UPDATE_PIN 483920902384";
  const char bad_digit[] = "CHANGE_UPDATE_PIN 48392a 902384";
  char current_pin[hydro::update::kPinLength + 1U] = {};
  char new_pin[hydro::update::kPinLength + 1U] = {};

  HYDRO_CHECK_EQ(hydro::update::parsePinChangeCommand(
                     missing_separator, std::strlen(missing_separator), current_pin,
                     sizeof(current_pin), new_pin, sizeof(new_pin)),
                 hydro::update::PinProvisionParseStatus::kInvalidFormat);
  HYDRO_CHECK_EQ(
      hydro::update::parsePinChangeCommand(bad_digit, std::strlen(bad_digit), current_pin,
                                           sizeof(current_pin), new_pin, sizeof(new_pin)),
      hydro::update::PinProvisionParseStatus::kInvalidFormat);
}