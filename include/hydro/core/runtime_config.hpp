#pragma once

// Локальный include/secrets.h подхватывается только если он существует вне
// публичного репозитория. Чистый clone использует безопасные пустые значения:
// Wi-Fi настраивается через SoftAP, OTA без локального пароля отключена.
#if defined(__has_include)
#if __has_include("secrets.h")
#include "secrets.h"
#define HYDRO_HAS_LOCAL_SECRETS 1
#endif
#endif

#if !defined(HYDRO_HAS_LOCAL_SECRETS)
namespace hydro {
namespace secrets {

constexpr char kWifiSsid[] = "";
constexpr char kWifiPassword[] = "";
constexpr char kWifiBackupSsid[] = "";
constexpr char kWifiBackupPassword[] = "";
constexpr char kHostname[] = "hydro";
constexpr char kOtaPassword[] = "";

}  // namespace secrets
}  // namespace hydro
#endif