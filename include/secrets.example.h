#pragma once

// Образец файла секретов.
//
// Порядок использования:
//   1. Скопировать этот файл в include/secrets.h.
//   2. Заполнить значения своими.
//
// include/secrets.h находится в .gitignore и в репозиторий не попадает.
// Сети Wi-Fi задаются владельцем через SoftAP-мастер при первом запуске.
// Эти четыре поля нужны только для однократной миграции старых прошивок;
// после переноса новые подключения берутся из NVS.

namespace hydro {
namespace secrets {

/// @brief Legacy SSID used only when migrating an old NVS-less installation.
constexpr char kWifiSsid[] = "";

/// @brief Legacy password used only when migrating an old NVS-less installation.
constexpr char kWifiPassword[] = "";

/// @brief Legacy backup SSID used only during migration.
constexpr char kWifiBackupSsid[] = "";

/// @brief Legacy backup password used only during migration.
constexpr char kWifiBackupPassword[] = "";

/// @brief Имя устройства в сети: mDNS-имя <hostname>.local и hostname DHCP.
constexpr char kHostname[] = "hydro";

/// @brief Пароль OTA-обновления (порт UDP 3232).
constexpr char kOtaPassword[] = "YOUR_OTA_PASSWORD";

}  // namespace secrets
}  // namespace hydro
