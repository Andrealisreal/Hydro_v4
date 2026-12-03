#pragma once

namespace hydro {

/// @brief Firmware version in MAJOR.MINOR.PATCH format.
///
/// @details Increment for changes to the firmware itself: fixes and small changes
/// increment patch, compatible features increment minor, and breaking changes
/// increment major. The commit number is not a software version.
constexpr char kFirmwareVersion[] = "0.2.1";

/// @brief Independent version of the embedded web interface.
///
/// @details The web interface can change independently from controller logic, so
/// its version is sent in status JSON and shown in every page header.
constexpr char kWebVersion[] = "0.4.0";

/// @brief Момент сборки прошивки.
constexpr char kFirmwareBuildDate[] = __DATE__ " " __TIME__;

}  // namespace hydro
