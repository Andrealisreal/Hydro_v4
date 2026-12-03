#include <Arduino.h>
#include <cstring>
#include <esp_system.h>

#include "hydro/app/boot_report.hpp"
#include "hydro/automation/automation.hpp"
#include "hydro/core/firmware_version.hpp"
#include "hydro/core/runtime_config.hpp"
#if defined(HYDRO_DIAG_WIFI_IMPACT)
#include "hydro/diag/wifi_impact.hpp"
#endif
#include "hydro/io/aht10_sensor.hpp"
#include "hydro/io/ds18b20_sensor.hpp"
#include "hydro/io/esp32_boot_validation.hpp"
#include "hydro/io/esp32_update_adapters.hpp"
#include "hydro/io/gpio_float_switch.hpp"
#include "hydro/io/gpio_status_led.hpp"
#include "hydro/io/i2c_bus_probe.hpp"
#include "hydro/io/iarduino_relay_bus.hpp"
#include "hydro/io/iarduino_water_quality_sensor.hpp"
#include "hydro/io/littlefs_journal.hpp"
#include "hydro/io/mqtt_settings_store.hpp"
#include "hydro/io/preferences_settings_store.hpp"
#include "hydro/io/rtc_clock_source.hpp"
#include "hydro/io/serial_log_sink.hpp"
#include "hydro/io/update_safety_adapter.hpp"
#include "hydro/io/wifi_settings_store.hpp"
#include "hydro/log/log_codes.hpp"
#include "hydro/log/log_file_sink.hpp"
#include "hydro/log/log_manager.hpp"
#include "hydro/net/link_stats.hpp"
#include "hydro/net/mqtt_publisher.hpp"
#include "hydro/net/ntp_client.hpp"
#include "hydro/net/ota_manager.hpp"
#include "hydro/net/telnet_log_server.hpp"
#include "hydro/net/wifi_manager.hpp"
#include "hydro/net/wifi_settings.hpp"
#include "hydro/relays/relay_controller.hpp"
#include "hydro/safety/float_debounce.hpp"
#include "hydro/safety/safety_logic.hpp"
#include "hydro/sensors/sensor_hub.hpp"
#include "hydro/service/service_mode.hpp"
#include "hydro/service/status_led.hpp"
#include "hydro/settings/settings_manager.hpp"
#include "hydro/time/time_manager.hpp"
#include "hydro/update/boot_validation.hpp"
#include "hydro/update/manifest_parser.hpp"
#include "hydro/update/pin_provision.hpp"
#include "hydro/update/update_mailbox.hpp"
#include "hydro/update/update_session.hpp"
#include "hydro/web/service_mailbox.hpp"
#include "hydro/web/settings_mailbox.hpp"
#include "hydro/web/status_store.hpp"
#include "hydro/web/web_server.hpp"
#include "hydro/web/wifi_mailbox.hpp"

namespace {

/// @brief Период прохода цикла управления, мс. Отдаёт время задачам Wi-Fi и OTA.
constexpr uint32_t kLoopPeriodMs = 10;

/// @brief Период чтения источника времени, мс.
///
/// @details Без периодического чтения время в памяти стоит на месте: расписания
/// работают по застывшему моменту, а страница монитора показывает неверное
/// время. DS1307 читается по I²C за единицы миллисекунд, поэтому раз в секунду
/// безопасно.
constexpr uint32_t kTimeRefreshMs = 1000;

/// @brief Как часто писать в журнал начало карантина часов, мс.
///
/// @details RTC может «мигать»: чтение fails, потом удаётся, потом снова fails.
/// Каждое восстановление сбрасывает карантин (как и требует заказчик), но писать
/// строку на каждый такой цикл нельзя — журнал заполнится мусором. Первое событие
/// пишется сразу, следующие — не чаще раза в пять минут.
constexpr uint32_t kTimeSuspectLogIntervalMs = 5u * 60u * 1000u;

/// @brief Как часто просить внеочередную сверку NTP при проблеме RTC, мс.
constexpr uint32_t kTimeRescueIntervalMs = hydro::net::ntp_defaults::kRecoverySyncIntervalMs;

/// @brief Период полной сверки фактических уровней реле, мс.
constexpr uint32_t kRelayVerifyIntervalMs = 30000;

/// @brief Период контрольной записи состояния цикла полива, мс.
constexpr uint32_t kPumpHeartbeatIntervalMs = 60000;

hydro::io::PreferencesSettingsStore g_settings_store;
hydro::settings::SettingsManager g_settings(g_settings_store);
hydro::io::PreferencesWifiSettingsStore g_wifi_settings_store;
hydro::net::WifiSettings g_wifi_settings{};
hydro::io::MqttSettingsStore g_mqtt_settings_store;
hydro::mqtt::MqttSettingsManager g_mqtt_settings(g_mqtt_settings_store);

/// @brief Журнал событий: единственная точка записи (этап P8).
hydro::log::LogManager g_log;
hydro::io::SerialLogSink g_serial_sink;
hydro::net::TelnetLogServer g_telnet_log;

/// @brief Файловый журнал в LittleFS: переживает перезагрузку (этап P12).
hydro::io::LittleFsJournal g_journal;
hydro::log::FileLogSink g_file_sink(g_journal);

hydro::io::RtcClockSource g_rtc;
hydro::time::TimeManager g_time(&g_rtc);
hydro::net::NtpClient g_ntp(g_time);

hydro::io::Ds18b20Sensor g_temperature_sensor;
hydro::io::Aht10Sensor g_aht10_sensor;
hydro::io::I2cBusProbe g_i2c_probe;
hydro::io::IarduinoWaterQualitySensor g_water_quality_sensor;
hydro::sensors::SensorHub g_sensors(g_temperature_sensor, g_i2c_probe);

#if defined(HYDRO_DIAG_WIFI_IMPACT)
/// @brief Расписание опыта «влияет ли Wi-Fi на 1-Wire».
hydro::diag::WifiImpactPlan g_wifi_impact;
uint32_t g_impact_reads = 0;  ///< Счётчик чтений на прошлой границе окна.
uint32_t g_impact_hits = 0;   ///< Счётчик попаданий на прошлой границе окна.
#endif

hydro::io::IarduinoRelayBus g_relay_bus;
hydro::relays::RelayController g_relays(g_relay_bus);

hydro::io::GpioFloatSwitch g_floats;
hydro::safety::SafetyLogic g_safety;

/// @brief Антидребезг поплавков: одиночный выброс не защёлкивает аварию.
hydro::safety::FloatDebounce g_float_min_debounce;
hydro::safety::FloatDebounce g_float_max_debounce;

/// @brief Действующие полярности поплавков, продублированные для быстрого чтения.
bool g_min_active_high = false;
bool g_max_active_high = false;

/// @brief Сервисный режим: ручное управление каналами (этап P11).
hydro::service::ServiceMode g_service;

/// @brief Светодиод индикации на GPIO26 (Б4).
hydro::io::GpioStatusLed g_led;
hydro::led::StatusLed g_led_logic;

/// @brief Счётчики сервисных команд для страницы и журнала.
uint32_t g_service_commands = 0;
uint32_t g_service_refused = 0;

/// @details Создаётся с умолчаниями: настройки из NVS применяются в setup()
/// через configure(), чтобы не зависеть от порядка инициализации глобалов.
hydro::automation::Automation g_automation(hydro::settings::kDefaults);

hydro::net::WifiManager g_wifi;
hydro::web::WifiSettingsMailbox g_wifi_box;
hydro::net::LinkStats g_link;
hydro::net::OtaManager g_ota;

/// @brief Проверка pending OTA-образа через загрузчик ESP32.
hydro::io::Esp32BootValidationPort g_boot_validation_port;
hydro::update::BootValidation g_boot_validation(g_boot_validation_port);

/// @brief Снимок состояния для веба: пишет цикл управления, читает задача HTTP.
hydro::web::StatusStore g_status;

/// @brief Update commands are copied from HTTP into the control loop.
hydro::update::UpdateMailbox g_update_box;

/// @brief Local update credentials and ESP32 OTA adapters.
hydro::io::PreferencesPinCredential g_update_credentials;
hydro::io::Esp32NonceSource g_update_nonce;
hydro::io::Esp32OtaImageSink g_update_sink;
#if defined(HYDRO_UPDATE_PUBLIC_KEY_BASE64)
constexpr char kUpdatePublicKeyBase64[] = HYDRO_UPDATE_PUBLIC_KEY_BASE64;
#else
constexpr char kUpdatePublicKeyBase64[] = "";
#endif
hydro::io::Esp32PackageVerifier g_update_verifier(kUpdatePublicKeyBase64);
hydro::update::PinAuthenticator g_update_pin(g_update_credentials, g_update_credentials);
hydro::io::UpdateSafetyAdapter g_update_safety(g_safety, g_service, g_relays);
hydro::update::UpdateSession g_update_session(g_update_pin, g_update_nonce, g_update_verifier,
                                              g_update_sink, g_update_safety);
hydro::update::UpdateCommand g_update_command{};
hydro::update::UpdateResult g_update_result{};
hydro::update::UpdateManifest g_update_manifest{};

/// @brief Буфер неблокирующей заводской команды задания PIN.
char g_pin_provision_line[hydro::update::kPinCommandLineCapacity] = {};
size_t g_pin_provision_length = 0;
bool g_pin_provision_overflow = false;
bool g_update_credentials_ready = false;

/// @brief Заявки на изменение настроек: веб кладёт, цикл управления применяет.
hydro::web::SettingsMailbox g_settings_box;

/// @brief Заявки на изменение MQTT: веб кладёт, цикл управления применяет.
hydro::web::MqttMailbox g_mqtt_box;

/// @brief Команды сервисного режима: веб кладёт, цикл управления исполняет.
hydro::web::ServiceMailbox g_service_box;

/// @brief Заявки на запуск этапов калибровки pH/TDS.
hydro::web::WaterQualityMailbox g_water_quality_box;

/// @brief HTTP-сервер в отдельной задаче FreeRTOS (этапы P9–P11).
hydro::web::WebServer g_web(g_status, g_settings_box, g_wifi_box, g_service_box, g_mqtt_box,
                            g_update_box, g_water_quality_box, &g_journal);

/// @brief MQTT transport task: reads snapshots, never controls loads.
hydro::net::MqttPublisher g_mqtt(g_status);

/// @brief Состояние Wi-Fi на прошлом проходе: нужно, чтобы печатать переходы.
hydro::net::WifiState g_last_wifi_state = hydro::net::WifiState::kIdle;

/// @brief Число успешных синхронизаций времени на прошлом проходе.
uint32_t g_last_time_syncs = 0;

/// @brief Признак достоверного времени на прошлом проходе.
bool g_last_time_reliable = false;

/// @brief Последнее напечатанное состояние карантина часов.
bool g_last_time_suspect = false;

/// @brief Последнее напечатанное состояние NTP-фолбэка.
bool g_last_time_network_fallback = false;

/// @brief Начало карантина уже попадало в журнал.
bool g_suspect_logged = false;

/// @brief Момент последней записи о начале карантина, millis().
uint32_t g_last_suspect_log_ms = 0;

/// @brief Длительность карантина часов в минутах — для журнала и подсказок.
constexpr int16_t kClockGraceMinutes = static_cast<int16_t>(hydro::time::kClockGraceMs / 60000u);

/// @brief Последний напечатанный исход измерения температуры.
hydro::sensors::TempStatus g_last_temp_status = hydro::sensors::TempStatus::kNoData;

/// @brief Последняя напечатанная температура, десятые доли °C.
int16_t g_last_temp_c10 = 0;

/// @brief Последнее напечатанное состояние шины 1-Wire.
hydro::sensors::TemperatureBus g_last_temperature_bus = hydro::sensors::TemperatureBus::kOk;

/// @brief Последняя напечатанная маска устройств I²C.
uint8_t g_last_i2c_mask = 0;

/// @brief Печаталась ли маска устройств хотя бы раз.
bool g_i2c_logged = false;

/// @brief Последнее напечатанное значение признака потери критичного модуля.
bool g_last_critical_failure = false;

/// @brief Последняя напечатанная стадия выращивания.
int g_last_stage = -1;

/// @brief Последнее напечатанное состояние освещения.
bool g_last_light_on = false;

/// @brief Последнее напечатанное состояние нагревателя.
bool g_last_heater_on = false;

/// @brief Последнее напечатанное состояние вентиляторов.
bool g_last_fans_on = false;

/// @brief Последнее напечатанное состояние насоса.
bool g_last_pump_on = false;
bool g_last_pump_held = false;

/// @brief Последняя записанная фаза цикла полива.
int g_last_pump_phase = -1;

/// @brief Последняя записанная маска условий полива.
uint8_t g_last_pump_gates = 0xFF;

/// @brief Последние записанные параметры текущей стадии.
uint16_t g_last_pump_run_seconds = 0xFFFF;
uint16_t g_last_pump_pause_minutes = 0xFFFF;

/// @brief Последние записанные уровни насоса до и после применения защиты.
uint16_t g_last_pump_demand = 0xFFFF;
uint16_t g_last_pump_applied = 0xFFFF;

/// @brief Последний момент контрольной записи фазы полива.
uint32_t g_last_pump_heartbeat_ms = 0;

/// @brief Состояние последней попытки записи набора нагрузок.
bool g_last_relay_apply_failed = false;
uint8_t g_last_relay_failure_mask = 0;

/// @brief Последний момент полной сверки уровней реле.
uint32_t g_last_relay_verify_ms = 0;

/// @brief Commit requests a reboot only after the HTTP result has been published.
bool g_update_restart_pending = false;

/// @brief Локальные критерии boot validation, установленные до первого loop().
bool g_safety_initialized = false;
bool g_relays_safe_at_start = false;
bool g_web_task_started = false;

/// @brief Последнее напечатанное состояние окна автополива.
bool g_last_window_open = false;

/// @brief Последняя напечатанная доступность полива (уровень ШИМ > 0).
bool g_last_watering_enabled = false;

/// @brief Перевести длительность в секунды для аргумента журнала.
///
/// @details Аргумент записи — `int16_t`, поэтому значения больше 32767 с
/// насыщаются: 9 часов работы насоса в записи и так невозможно отличить от
/// суток, а молчаливое переполнение превратило бы число в отрицательное.
int16_t logSeconds(uint32_t duration_ms) {
  const uint32_t seconds = duration_ms / 1000u;
  return static_cast<int16_t>(seconds > 32767u ? 32767u : seconds);
}

/// @brief Длительность в минутах для аргумента журнала (насыщение на int16).
///
/// @details Пауза полива измеряется часами: 480 минут в секундах не помещаются
/// в аргумент записи, а в минутах помещаются с запасом.
int16_t logMinutes(uint32_t duration_ms) {
  const uint32_t minutes = duration_ms / 60000u;
  return static_cast<int16_t>(minutes > 32767u ? 32767u : minutes);
}

/// @brief Биты состояния условий цикла полива.
constexpr uint8_t kPumpGateWindow = 1u << 0;
constexpr uint8_t kPumpGatePwm = 1u << 1;
constexpr uint8_t kPumpGateSafety = 1u << 2;
constexpr uint8_t kPumpGateTime = 1u << 3;
constexpr uint8_t kPumpGateHold = 1u << 4;
constexpr uint8_t kPumpGateCriticalI2c = 1u << 5;
constexpr uint8_t kPumpGateService = 1u << 6;

/// @brief Собрать диагностическую маску условий полива.
uint8_t pumpGateMask(const hydro::automation::AutomationStatus& status,
                     const hydro::safety::SafetyVerdict& verdict) noexcept {
  uint8_t mask = 0;
  if (status.window_open) {
    mask |= kPumpGateWindow;
  }
  if (g_settings.current().pump_pwm_level > 0) {
    mask |= kPumpGatePwm;
  }
  if (verdict.pump_allowed) {
    mask |= kPumpGateSafety;
  }
  if (g_time.isReliable()) {
    mask |= kPumpGateTime;
  }
  if (status.hold_remaining_ms > 0) {
    mask |= kPumpGateHold;
  }
  if (verdict.loads_safe_required) {
    mask |= kPumpGateCriticalI2c;
  }
  if (g_service.active()) {
    mask |= kPumpGateService;
  }
  return mask;
}

#if defined(HYDRO_DIAG_WIFI_IMPACT)
/// @brief Счётчик для аргумента журнала (насыщение на int16).
int16_t logCount(uint32_t value) {
  return static_cast<int16_t>(value > 32767u ? 32767u : value);
}
#endif

/// @brief Текст исхода загрузки настроек для Serial.
const char* loadStatusText(hydro::settings::LoadStatus status) {
  switch (status) {
    case hydro::settings::LoadStatus::kLoaded:
      return "loaded from storage";
    case hydro::settings::LoadStatus::kDefaultsNoData:
      return "no saved block, defaults used";
    case hydro::settings::LoadStatus::kDefaultsReadError:
      return "storage read error, defaults used";
    case hydro::settings::LoadStatus::kDefaultsCorrupted:
      return "corrupted block, defaults used";
    case hydro::settings::LoadStatus::kDefaultsUnsupportedVersion:
      return "unsupported schema version, defaults used";
    case hydro::settings::LoadStatus::kDefaultsInvalid:
      return "block failed validation, defaults used";
  }
  return "unknown";
}

/// @brief Текст исхода работы с часами для Serial.
const char* timeStatusText(hydro::time::TimeStatus status) {
  switch (status) {
    case hydro::time::TimeStatus::kOk:
      return "ok";
    case hydro::time::TimeStatus::kNoSource:
      return "no RTC source";
    case hydro::time::TimeStatus::kReadFailed:
      return "RTC did not answer";
    case hydro::time::TimeStatus::kInvalidTime:
      return "time out of range";
    case hydro::time::TimeStatus::kRtcWriteFailed:
      return "RTC write failed";
  }
  return "unknown";
}

/// @brief Напечатать дату и время.
void printDateTime(const char* prefix, const hydro::time::DateTime& value) {
  Serial.printf(F("%s%04u-%02u-%02u %02u:%02u:%02u\n"), prefix, static_cast<unsigned>(value.year),
                static_cast<unsigned>(value.month), static_cast<unsigned>(value.day),
                static_cast<unsigned>(value.hour), static_cast<unsigned>(value.minute),
                static_cast<unsigned>(value.second));
}

/// @brief Загрузить настройки и сообщить исход.
void loadSettings() {
  if (!g_settings_store.begin(false)) {
    g_log.log(millis(), hydro::log::EventCode::kSettingsSaveFailed);
    Serial.println(F("[settings] NVS open failed, defaults used"));
    return;
  }
  const hydro::settings::LoadStatus status = g_settings.load();
  Serial.printf(F("[settings] %s\n"), loadStatusText(status));

  switch (status) {
    case hydro::settings::LoadStatus::kLoaded:
      g_log.log(millis(), hydro::log::EventCode::kSettingsLoaded,
                static_cast<int16_t>(hydro::settings::kSchemaVersion));
      break;
    case hydro::settings::LoadStatus::kDefaultsNoData:
    case hydro::settings::LoadStatus::kDefaultsReadError:
      g_log.log(millis(), hydro::log::EventCode::kSettingsDefaults);
      break;
    case hydro::settings::LoadStatus::kDefaultsCorrupted:
    case hydro::settings::LoadStatus::kDefaultsUnsupportedVersion:
      g_log.log(millis(), hydro::log::EventCode::kSettingsCorrupted);
      break;
    case hydro::settings::LoadStatus::kDefaultsInvalid:
      g_log.log(millis(), hydro::log::EventCode::kSettingsCorrupted);
      Serial.printf(F("[settings] rejected field: %s\n"),
                    hydro::settings::fieldName(g_settings.lastRejectedField()));
      g_log.log(millis(), hydro::log::EventCode::kSettingsFieldRejected,
                static_cast<int16_t>(g_settings.lastRejectedField()));
      break;
  }

  // Первое включение или порча блока: создаём валидный блок в NVS, иначе
  // каждая загрузка будет начинаться с пустого хранилища.
  if (status != hydro::settings::LoadStatus::kLoaded) {
    const bool saved = g_settings.persist();
    g_log.log(millis(), saved ? hydro::log::EventCode::kSettingsSaved
                              : hydro::log::EventCode::kSettingsSaveFailed);
    Serial.printf(F("[settings] defaults %s\n"), saved ? "written to storage" : "NOT written");
  }
}

/// @brief Load the independent MQTT block and keep MQTT disabled on failure.
void loadMqttSettings() {
  if (!g_mqtt_settings_store.begin(false)) {
    Serial.println(F("[mqtt] NVS open failed, MQTT disabled"));
    return;
  }
  const hydro::mqtt::LoadStatus status = g_mqtt_settings.load();
  switch (status) {
    case hydro::mqtt::LoadStatus::kLoaded:
      Serial.printf(F("[mqtt] settings loaded, %s\n"),
                    g_mqtt_settings.current().enabled ? "enabled" : "disabled");
      break;
    case hydro::mqtt::LoadStatus::kDefaultsNoData:
      if (!g_mqtt_settings.persist()) {
        Serial.println(F("[mqtt] default settings write failed"));
      }
      Serial.println(F("[mqtt] no saved settings, MQTT disabled"));
      break;
    case hydro::mqtt::LoadStatus::kDefaultsReadError:
    case hydro::mqtt::LoadStatus::kDefaultsCorrupted:
    case hydro::mqtt::LoadStatus::kDefaultsUnsupportedVersion:
    case hydro::mqtt::LoadStatus::kDefaultsInvalid:
      Serial.println(F("[mqtt] settings invalid, MQTT disabled"));
      break;
  }
}

/// @brief Загрузить сохранённые Wi-Fi-профили.
///
/// @details Новая установка не получает сети из secrets.h: production-образ
/// переносим между владельцами. При отсутствии блока остаётся provisioning AP.
void loadWifiSettings() {
  hydro::net::setWifiDefaults(g_wifi_settings);
  if (!g_wifi_settings_store.begin(false)) {
    Serial.println(F("[wifi] NVS open failed, provisioning AP will be used"));
    return;
  }
  const hydro::io::WifiStoreReadStatus status = g_wifi_settings_store.read(g_wifi_settings);
  if (status == hydro::io::WifiStoreReadStatus::kOk) {
    Serial.printf(F("[wifi] saved profiles: %u\n"),
                  static_cast<unsigned>(g_wifi_settings.profile_count));
    return;
  }
  hydro::net::WifiSettings legacy{};
  hydro::net::setWifiDefaults(legacy);
  (void)hydro::net::copyWifiText(legacy.profiles[0].ssid, sizeof(legacy.profiles[0].ssid),
                                 hydro::secrets::kWifiSsid);
  (void)hydro::net::copyWifiText(legacy.profiles[0].password, sizeof(legacy.profiles[0].password),
                                 hydro::secrets::kWifiPassword);
  legacy.profile_count = legacy.profiles[0].ssid[0] == '\0' ? 0 : 1;
  if (legacy.profile_count < hydro::net::kWifiMaxProfiles &&
      hydro::secrets::kWifiBackupSsid[0] != '\0') {
    (void)hydro::net::copyWifiText(legacy.profiles[legacy.profile_count].ssid,
                                   sizeof(legacy.profiles[legacy.profile_count].ssid),
                                   hydro::secrets::kWifiBackupSsid);
    (void)hydro::net::copyWifiText(legacy.profiles[legacy.profile_count].password,
                                   sizeof(legacy.profiles[legacy.profile_count].password),
                                   hydro::secrets::kWifiBackupPassword);
    ++legacy.profile_count;
  }
  hydro::net::WifiValidationError legacy_error = hydro::net::WifiValidationError::kNone;
  if (hydro::net::validateWifiSettings(legacy, legacy_error) && legacy.profile_count > 0) {
    g_wifi_settings = legacy;
    if (g_wifi_settings_store.write(g_wifi_settings)) {
      Serial.printf(F("[wifi] migrated %u compile-time profile(s) to NVS\n"),
                    static_cast<unsigned>(g_wifi_settings.profile_count));
      return;
    }
  }
  if (!g_wifi_settings_store.write(g_wifi_settings)) {
    Serial.println(F("[wifi] default provisioning settings write failed"));
  } else {
    Serial.println(F("[wifi] no saved profiles, provisioning AP will be used"));
  }
}

/// @brief Прочитать время из RTC и сообщить состояние.
void initTime() {
  g_time.setUtcOffsetMinutes(g_settings.current().utc_offset_minutes);

  if (!g_rtc.begin()) {
    g_log.log(millis(), hydro::log::EventCode::kTimeRtcMissing, 0x68);
    Serial.println(F("[time] RTC 0x68 not found, time is unreliable"));
    return;
  }
  const hydro::time::TimeStatus status = g_time.refresh(millis());
  Serial.printf(F("[time] RTC read: %s\n"), timeStatusText(status));
  if (g_time.isReliable()) {
    printDateTime("[time] local: ", g_time.localTime());
  } else {
    g_log.log(millis(), hydro::log::EventCode::kTimeReadFailed);
    Serial.println(F("[time] automatic watering is blocked until time is valid"));
  }
  g_ntp.begin();
}

/// @brief Инициализировать датчики и сообщить, что найдено.
void initSensors() {
  g_i2c_probe.begin();
  const bool water_quality_found = g_water_quality_sensor.begin();
  Serial.printf(F("[sensors] pH 0x%02X/TDS 0x%02X: %s\n"),
                static_cast<unsigned>(hydro::io::IarduinoWaterQualitySensor::kPhAddress),
                static_cast<unsigned>(hydro::io::IarduinoWaterQualitySensor::kTdsAddress),
                water_quality_found ? "found" : "NOT found");
  const bool climate_found = g_aht10_sensor.begin();
  Serial.printf(F("[sensors] AHT10 on I2C 0x%02X: %s\n"),
                static_cast<unsigned>(hydro::io::Aht10Sensor::kAddress),
                climate_found ? "found" : "NOT found");
  const bool temp_found = g_temperature_sensor.begin();
  Serial.printf(F("[sensors] DS18B20 on GPIO%u: %s, %u device(s)\n"),
                static_cast<unsigned>(hydro::io::Ds18b20Sensor::kPin),
                temp_found ? "found" : "NOT found",
                static_cast<unsigned>(g_temperature_sensor.deviceCount()));
  g_sensors.begin();
}

/// @brief Напечатать состояние устройств на шине I²C при первом опросе.
void printI2cTable(const hydro::sensors::I2cPollResult& result) {
  Serial.println(F("[sensors] I2C bus:"));
  for (uint8_t i = 0; i < hydro::sensors::kI2cDeviceCount; ++i) {
    const hydro::sensors::I2cDeviceSpec& spec = hydro::sensors::kI2cDevices[i];
    Serial.printf(F("[sensors]   0x%02X %-11s %s\n"), static_cast<unsigned>(spec.address),
                  spec.name,
                  (result.states[i] == hydro::sensors::DeviceState::kOk) ? "ok" : "MISSING");
  }
}

/// @brief Сообщить изменения температуры и состава шины I²C.
///
/// @details Печать по переходам, а не каждый опрос: Serial не должен работать
/// непрерывно, а оператору нужны только изменения.
void logSensors() {
  const hydro::sensors::SensorSnapshot& snap = g_sensors.snapshot();

  if (snap.temperature_status != g_last_temp_status) {
    g_last_temp_status = snap.temperature_status;
    g_last_temp_c10 = snap.temperature_c10;
    if (snap.temperature_status == hydro::sensors::TempStatus::kOk) {
      Serial.printf(F("[sensors] water temperature %.1f C\n"),
                    static_cast<double>(snap.temperature_c10) / 10.0);
    } else {
      Serial.printf(F("[sensors] water temperature: %s, heater stays off\n"),
                    hydro::sensors::toString(snap.temperature_status));
    }
  } else if (snap.temperature_status == hydro::sensors::TempStatus::kOk) {
    const int16_t delta = static_cast<int16_t>(snap.temperature_c10 - g_last_temp_c10);
    if (delta >= 5 || delta <= -5) {
      g_last_temp_c10 = snap.temperature_c10;
      Serial.printf(F("[sensors] water temperature %.1f C\n"),
                    static_cast<double>(snap.temperature_c10) / 10.0);
    }
  }

  // Состояние шины 1-Wire пишется в журнал по переходам: раньше потеря датчика
  // не оставляла следа, и восстановить историю отказа было невозможно.
  const hydro::sensors::TemperatureBus bus = g_temperature_sensor.busState();
  if (bus != g_last_temperature_bus) {
    g_last_temperature_bus = bus;
    if (bus == hydro::sensors::TemperatureBus::kOk) {
      g_log.log(millis(), hydro::log::EventCode::kTemperatureFound);
    } else {
      g_log.log(millis(), hydro::log::EventCode::kTemperatureLost, static_cast<int16_t>(bus));
    }
    Serial.printf(F("[sensors] 1-Wire bus: %s\n"), hydro::sensors::toString(bus));
  }

  if (!g_i2c_logged) {
    g_i2c_logged = true;
    g_last_i2c_mask = snap.i2c.present_mask;
    printI2cTable(snap.i2c);
  } else if (snap.i2c.present_mask != g_last_i2c_mask) {
    const uint8_t changed = static_cast<uint8_t>(snap.i2c.present_mask ^ g_last_i2c_mask);
    g_last_i2c_mask = snap.i2c.present_mask;
    for (uint8_t i = 0; i < hydro::sensors::kI2cDeviceCount; ++i) {
      if ((changed & (1u << i)) == 0) {
        continue;
      }
      const hydro::sensors::I2cDeviceSpec& spec = hydro::sensors::kI2cDevices[i];
      const bool present = snap.i2c.states[i] == hydro::sensors::DeviceState::kOk;
      g_log.log(
          millis(),
          present ? hydro::log::EventCode::kI2cDeviceFound : hydro::log::EventCode::kI2cDeviceLost,
          static_cast<int16_t>(spec.address));
      Serial.printf(F("[sensors] 0x%02X %s %s\n"), static_cast<unsigned>(spec.address), spec.name,
                    present ? "found" : "LOST");
    }
  }

  if (snap.critical_failure != g_last_critical_failure) {
    g_last_critical_failure = snap.critical_failure;
    g_log.log(millis(), snap.critical_failure ? hydro::log::EventCode::kAlarmCriticalI2c
                                              : hydro::log::EventCode::kAlarmCriticalI2cCleared);
    Serial.println(snap.critical_failure
                       ? F("[sensors] CRITICAL module lost, loads must stay in safe state")
                       : F("[sensors] critical modules back, loads may be enabled"));
  }
}

/// @brief Инициализировать релейные модули и перевести нагрузки в безопасное
/// состояние (план §P4.4).
void initRelays() {
  const uint16_t requested_hz = g_settings.current().pump_pwm_freq_hz;
  const bool ok = g_relays.begin(requested_hz);

  Serial.printf(
      F("[relays] 0x08 light %s, 0x09 heater/compressor %s, 0x10 fans/pump %s\n"),
      g_relays.isModuleAvailable(hydro::relays::RelayModule::kLight) ? "ok" : "MISSING",
      g_relays.isModuleAvailable(hydro::relays::RelayModule::kHeaterCompressor) ? "ok" : "MISSING",
      g_relays.isModuleAvailable(hydro::relays::RelayModule::kFanPump) ? "ok" : "MISSING");
  Serial.printf(F("[relays] PWM %u Hz (requested %u)\n"),
                static_cast<unsigned>(g_relays.pwmFrequency()),
                static_cast<unsigned>(requested_hz));
  if (g_relays.pwmFrequency() != requested_hz) {
    Serial.println(F("[relays] requested frequency is outside module range, clamped"));
  }

  // Сверка с фактическим состоянием каналов: библиотека не подтверждает запись,
  // поэтому единственный способ убедиться — прочитать уровни обратно.
  const uint8_t mismatches = g_relays.verify();
  g_relays_safe_at_start = ok && mismatches == 0;
  g_log.log(millis(), hydro::log::EventCode::kRelayVerify, static_cast<int16_t>(mismatches));
  Serial.printf(F("[relays] safe state %s, channel mismatches: %u\n"), ok ? "applied" : "FAILED",
                static_cast<unsigned>(mismatches));
  if (!ok || mismatches > 0) {
    Serial.println(F("[relays] loads may be in unknown state, check wiring"));
  }
}

/// @brief Запомнить действующие полярности поплавков.
///
/// @details Нужны для пересчёта сырого уровня в срабатывание в `buildSafetyInput()`
/// и для публикации снимка. Хранятся рядом с адаптером, потому что логика входа
/// и разбор уровня должны быть согласованы в одном месте.
void applyFloatPolarity() {
  const hydro::settings::Settings& current = g_settings.current();
  g_min_active_high = current.float_min_polarity == hydro::settings::FloatPolarity::kActiveHigh;
  g_max_active_high = current.float_max_polarity == hydro::settings::FloatPolarity::kActiveHigh;
}

/// @brief Входы правил безопасности из текущего состояния подсистем.
hydro::safety::SafetyInput buildSafetyInput() {
  hydro::safety::SafetyInput input;
  // Сырой уровень проходит антидребезг: одиночный выброс на линии с подтяжкой
  // 1 кОм не должен защёлкивать аварию до перезагрузки (инцидент 2026-11-21).
  const bool min_active =
      hydro::safety::isFloatActive(g_floats.rawLevelHighMin(), g_min_active_high);
  const bool max_active =
      hydro::safety::isFloatActive(g_floats.rawLevelHighMax(), g_max_active_high);
  const uint32_t now_ms = millis();
  const bool min_stable = g_float_min_debounce.feed(min_active, now_ms);
  const bool max_stable = g_float_max_debounce.feed(max_active, now_ms);
  input.level_min =
      min_stable ? hydro::safety::FloatReading::kActive : hydro::safety::FloatReading::kInactive;
  input.level_max =
      max_stable ? hydro::safety::FloatReading::kActive : hydro::safety::FloatReading::kInactive;

  const hydro::sensors::SensorSnapshot& snap = g_sensors.snapshot();
  input.temperature_valid = snap.temperature_status == hydro::sensors::TempStatus::kOk;
  input.time_valid = g_time.isReliable();
  input.critical_i2c_failure = snap.critical_failure;
  return input;
}

/// @brief Настроить поплавки и проверить состояние защиты при старте.
void initSafety() {
  g_floats.begin(g_settings.current().float_min_polarity, g_settings.current().float_max_polarity);
  applyFloatPolarity();
  // Первое чтение задаёт устойчивое состояние без окна: иначе первые полсекунды
  // после старта поплавок считался бы «не сработавшим» независимо от уровня.
  g_float_min_debounce.reset(
      hydro::safety::isFloatActive(g_floats.rawLevelHighMin(), g_min_active_high));
  g_float_max_debounce.reset(
      hydro::safety::isFloatActive(g_floats.rawLevelHighMax(), g_max_active_high));
  g_safety.update(buildSafetyInput());
  g_safety_initialized = true;

  const hydro::safety::SafetyVerdict& verdict = g_safety.verdict();
  // Первый проход выполняется до запуска цикла журналирования, и фронт
  // alarm_started терялся: защёлка при старте не оставляла записи в журнале,
  // а баннер на страницах при этом был (инцидент 2026-11-21).
  if (verdict.low_level_latched) {
    g_log.log(millis(), hydro::log::EventCode::kAlarmLowLevel);
  }
  Serial.printf(F("[safety] floats: min GPIO%u %s, max GPIO%u %s\n"),
                static_cast<unsigned>(hydro::io::GpioFloatSwitch::kPinMin),
                verdict.low_level_latched ? "TRIGGERED" : "ok",
                static_cast<unsigned>(hydro::io::GpioFloatSwitch::kPinMax),
                verdict.overflow ? "TRIGGERED" : "ok");
  Serial.printf(
      F("[safety] polarity: min %s, max %s\n"),
      g_settings.current().float_min_polarity == hydro::settings::FloatPolarity::kActiveLow
          ? "active-low"
          : "active-high",
      g_settings.current().float_max_polarity == hydro::settings::FloatPolarity::kActiveLow
          ? "active-low"
          : "active-high");
  if (verdict.low_level_latched) {
    Serial.println(F("[safety] LOW WATER LEVEL LATCHED: pump and heater blocked until reboot"));
  }
  if (verdict.overflow) {
    Serial.println(F("[safety] overflow reported: float at maximum, automation keeps running"));
  }
}

/// @brief Выполнить один шаг проверки pending OTA-образа.
///
/// @details Проверка вызывается после локального управленческого прохода и после
/// попытки запуска веб-задачи. Wi-Fi не является обязательным: автоматика и
/// защита должны оставаться работоспособными без сети.
void updateBootValidation(bool network_available) {
  hydro::update::BootValidationInput input{};
  input.safety_initialized = g_safety_initialized;
  input.critical_i2c_failure = g_sensors.snapshot().critical_failure;
  // The initial safe write and read-back are the boot criterion. Later automation
  // is allowed to turn healthy loads on normally during the validation window.
  input.relays_safe = g_relays_safe_at_start && !g_last_relay_apply_failed;
  input.heap_free = static_cast<uint32_t>(esp_get_free_heap_size());
  input.heap_min_free = static_cast<uint32_t>(esp_get_minimum_free_heap_size());
  input.network_available = network_available;
  input.web_task_started = g_web_task_started;

  const hydro::update::BootValidationAction action = g_boot_validation.update(millis(), input);
  switch (action) {
    case hydro::update::BootValidationAction::kStarted:
      g_log.log(millis(), hydro::log::EventCode::kBootValidationStarted);
      Serial.println(F("[update] boot validation started, window 60 s"));
      break;
    case hydro::update::BootValidationAction::kValidated:
      g_log.log(millis(), hydro::log::EventCode::kBootValidationValidated);
      Serial.println(F("[update] boot validation passed"));
      break;
    case hydro::update::BootValidationAction::kRollbackRequested:
      g_log.log(millis(), hydro::log::EventCode::kBootValidationRollbackRequested,
                static_cast<int16_t>(g_boot_validation.failure()));
      Serial.println(F("[update] boot validation failed, rollback requested"));
      break;
    case hydro::update::BootValidationAction::kFailed:
      g_log.log(millis(), hydro::log::EventCode::kBootValidationFailed,
                static_cast<int16_t>(g_boot_validation.failure()));
      Serial.println(F("[update] bootloader rollback operation failed"));
      break;
    case hydro::update::BootValidationAction::kNone:
      break;
  }
}

/// @brief Сообщить изменения состояния защиты.
///
/// @details Перелив печатается как информация: он не меняет поведение
/// автоматики (решение заказчика от 2026-11-20).
void logSafety() {
  const hydro::safety::SafetyVerdict& verdict = g_safety.verdict();
  const uint32_t now_ms = millis();
  if (verdict.alarm_started) {
    g_log.log(now_ms, hydro::log::EventCode::kAlarmLowLevel);
  }
  if (verdict.overflow_started) {
    g_log.log(now_ms, hydro::log::EventCode::kAlarmOverflowStart);
  }
  if (verdict.overflow_ended) {
    g_log.log(now_ms, hydro::log::EventCode::kAlarmOverflowEnd);
  }
}

/// @brief Напечатать изменения состояния автоматики.
///
/// @details Только переходы: Serial не должен работать непрерывно, а оператору
/// нужны моменты включения и выключения нагрузок.
///
/// @note Во время сервисного сеанса переходы нагрузок не пишутся: физически
/// каналами управляет оператор, и строка «насос включён» по решению автоматики
/// вводила бы в заблуждение. Действия оператора журналируются отдельно
/// (`service/*`), а состояние нагрузок при возврате к автоматике снова
/// сравнивается с последним записанным.
void logAutomation() {
  const hydro::automation::AutomationStatus& status = g_automation.status();
  const uint32_t now_ms = millis();
  const bool log_loads = !g_service.active();

  if (status.stage != g_last_stage) {
    g_last_stage = status.stage;
    g_log.log(now_ms, hydro::log::EventCode::kStageChanged, static_cast<int16_t>(status.stage));
  }

  // Окно и доступность полива пишутся независимо от сервисного режима: это
  // условия, а не состояние нагрузки. По ним видно, почему насос молчит.
  if (status.window_open != g_last_window_open) {
    g_last_window_open = status.window_open;
    g_log.log(now_ms, status.window_open ? hydro::log::EventCode::kPumpWindowOpen
                                         : hydro::log::EventCode::kPumpWindowClose);
  }
  const bool watering_enabled = g_settings.current().pump_pwm_level > 0;
  if (watering_enabled != g_last_watering_enabled) {
    g_last_watering_enabled = watering_enabled;
    if (!watering_enabled) {
      g_log.log(now_ms, hydro::log::EventCode::kPumpDisabled,
                static_cast<int16_t>(g_settings.current().pump_pwm_level));
    }
  }

  const uint8_t gates = pumpGateMask(status, g_safety.verdict());
  if (gates != g_last_pump_gates) {
    g_last_pump_gates = gates;
    g_log.log(now_ms, hydro::log::EventCode::kPumpGates, static_cast<int16_t>(gates));
  }

  if (static_cast<int>(status.pump_phase) != g_last_pump_phase) {
    g_last_pump_phase = static_cast<int>(status.pump_phase);
    g_log.log(now_ms, hydro::log::EventCode::kPumpPhase, static_cast<int16_t>(g_last_pump_phase));
  }

  if (status.pump_run_seconds != g_last_pump_run_seconds) {
    g_last_pump_run_seconds = status.pump_run_seconds;
    g_log.log(now_ms, hydro::log::EventCode::kPumpConfigRun,
              static_cast<int16_t>(status.pump_run_seconds));
  }
  if (status.pump_pause_minutes != g_last_pump_pause_minutes) {
    g_last_pump_pause_minutes = status.pump_pause_minutes;
    g_log.log(now_ms, hydro::log::EventCode::kPumpConfigPause,
              static_cast<int16_t>(status.pump_pause_minutes));
  }

  const uint16_t pump_demand = g_automation.demand().pump_pwm;
  if (pump_demand != g_last_pump_demand) {
    g_last_pump_demand = pump_demand;
    g_log.log(now_ms, hydro::log::EventCode::kPumpDemand, static_cast<int16_t>(pump_demand));
  }

  if (g_last_pump_heartbeat_ms == 0 ||
      static_cast<uint32_t>(now_ms - g_last_pump_heartbeat_ms) >= kPumpHeartbeatIntervalMs) {
    g_last_pump_heartbeat_ms = now_ms;
    g_log.log(now_ms, hydro::log::EventCode::kPumpHeartbeat, logMinutes(status.pump_remaining_ms));
  }

  if (!log_loads) {
    return;
  }
  if (status.light_on != g_last_light_on) {
    g_last_light_on = status.light_on;
    g_log.log(now_ms,
              status.light_on ? hydro::log::EventCode::kLightOn : hydro::log::EventCode::kLightOff);
  }
  if (status.heater_on != g_last_heater_on) {
    g_last_heater_on = status.heater_on;
    g_log.log(now_ms, status.heater_on ? hydro::log::EventCode::kHeaterOn
                                       : hydro::log::EventCode::kHeaterOff);
  }
  if (status.fans_on != g_last_fans_on) {
    g_last_fans_on = status.fans_on;
    g_log.log(now_ms,
              status.fans_on ? hydro::log::EventCode::kFanOn : hydro::log::EventCode::kFanOff);
  }
  const bool pump_on = status.pump_phase == hydro::pump::PumpPhase::kRunning;
  if (pump_on != g_last_pump_on) {
    g_last_pump_on = pump_on;
    if (pump_on) {
      // Пуск: уровень ШИМ и сколько насос перед этим ждал. Пауза пишется
      // фактическая, а не настроенная: окно могло закрыться и открыться, и
      // тогда ожидание короче.
      g_log.log(now_ms, hydro::log::EventCode::kPumpOn,
                static_cast<int16_t>(g_automation.demand().pump_pwm));
      g_log.log(now_ms, hydro::log::EventCode::kPumpPause, logSeconds(status.pump_last_pause_ms));
    } else {
      // Остановка: сколько насос проработал. Это и есть время полива.
      g_log.log(now_ms, hydro::log::EventCode::kPumpOff, logSeconds(status.pump_last_run_ms));
    }
  }
  // Заморозка цикла: таймер фазы стоит, пока идёт удержание. Без этой пары
  // записей сбой I²C выглядел бы как «пауза сама по себе перестала идти».
  if (status.pump_held != g_last_pump_held) {
    g_last_pump_held = status.pump_held;
    g_log.log(
        now_ms,
        status.pump_held ? hydro::log::EventCode::kPumpHold : hydro::log::EventCode::kPumpResume,
        logMinutes(status.pump_remaining_ms));
  }
}

/// @brief Напечатать переход состояния Wi-Fi в Serial.
void logWifiTransition() {
  const hydro::net::WifiState state = g_wifi.state();
  if (state == g_last_wifi_state) {
    return;
  }
  g_last_wifi_state = state;
  const uint32_t now_ms = millis();

  switch (state) {
    case hydro::net::WifiState::kConnecting:
      g_log.log(now_ms, hydro::log::EventCode::kWifiConnecting,
                static_cast<int16_t>(g_wifi.attempt()));
      Serial.printf(F("[wifi] CONNECTING ssid=%s, attempt %u\n"), g_wifi.currentSsid(),
                    static_cast<unsigned>(g_wifi.attempt()));
      break;
    case hydro::net::WifiState::kConnected:
      g_log.log(now_ms, hydro::log::EventCode::kWifiConnected);
      Serial.printf(F("[wifi] CONNECTED ssid=%s ip=%s rssi=%d dBm\n"), g_wifi.currentSsid(),
                    g_wifi.ipAddress(), static_cast<int>(g_wifi.rssi()));
      if (g_link.disconnectCount() > 0) {
        // Длительность потери — критерий этапа P7: связь должна восстанавливаться
        // сама, без перезагрузки контроллера.
        g_log.log(now_ms, hydro::log::EventCode::kWifiLost,
                  static_cast<int16_t>(g_link.lastOutageMs() / 1000U));
        Serial.printf(F("[wifi] link restored after %u ms outage (longest %u ms, losses %u)\n"),
                      static_cast<unsigned>(g_link.lastOutageMs()),
                      static_cast<unsigned>(g_link.longestOutageMs()),
                      static_cast<unsigned>(g_link.disconnectCount()));
      }
      break;
    case hydro::net::WifiState::kBackoff:
      g_log.log(now_ms, hydro::log::EventCode::kWifiBackoff,
                static_cast<int16_t>(g_wifi.backoffRemainingMs(now_ms)));
      Serial.printf(F("[wifi] BACKOFF, next attempt in %u ms\n"),
                    static_cast<unsigned>(g_wifi.backoffRemainingMs(now_ms)));
      break;
    case hydro::net::WifiState::kIdle:
      break;
  }
}

/// @brief Сообщить об успешной сверке времени по сети.
void logTimeSync() {
  if (g_time.referenceCount() == g_last_time_syncs) {
    return;
  }
  g_last_time_syncs = g_time.referenceCount();
  g_log.log(millis(), hydro::log::EventCode::kTimeSynced,
            static_cast<int16_t>(g_time.referenceCount()));
  printDateTime("[time] synchronized: ", g_time.localTime());
  if (g_time.lastStatus() == hydro::time::TimeStatus::kRtcWriteFailed) {
    g_log.log(millis(), hydro::log::EventCode::kTimeReadFailed);
    Serial.println(F("[time] RTC write failed, time will not survive reboot"));
  }
}

/// @brief Сообщить о переходе времени между достоверным и недостоверным.
///
/// @details Недостоверное время запрещает автополив (AGENTS.md §9.3.5), поэтому
/// переход обязан быть в журнале: иначе отказ автоматики выглядит беспричинным.
/// Отдельной строкой пишется начало карантина: это ещё не отказ, и оператору
/// важно видеть, что часы «замолчали» и сколько осталось до решения.
void logTimeReliability() {
  const bool reliable = g_time.isReliable();
  const bool suspect = g_time.isSuspect();
  const bool network_fallback = g_time.isNetworkFallback();
  const uint32_t now_ms = millis();

  if (suspect != g_last_time_suspect) {
    g_last_time_suspect = suspect;
    if (suspect) {
      // «Мигающий» RTC не должен засыпать журнал одинаковыми строками: первое
      // событие пишется сразу, следующие — не чаще раза в пять минут.
      const bool due = !g_suspect_logged || static_cast<uint32_t>(now_ms - g_last_suspect_log_ms) >=
                                                kTimeSuspectLogIntervalMs;
      g_suspect_logged = true;
      g_last_suspect_log_ms = now_ms;
      if (due) {
        g_log.log(now_ms, hydro::log::EventCode::kTimeSuspect,
                  static_cast<int16_t>(kClockGraceMinutes));
      }
      Serial.println(F("[time] clock silent, grace period started, automation keeps running"));
    }
  }
  if (network_fallback != g_last_time_network_fallback) {
    g_last_time_network_fallback = network_fallback;
    if (network_fallback) {
      g_log.log(now_ms, hydro::log::EventCode::kTimeNetworkFallback,
                static_cast<int16_t>(kClockGraceMinutes));
      Serial.println(F("[time] RTC grace expired, automation uses NTP fallback"));
    }
  }

  if (reliable == g_last_time_reliable) {
    return;
  }
  g_last_time_reliable = reliable;
  g_log.log(now_ms, reliable ? hydro::log::EventCode::kWarnTimeReliable
                             : hydro::log::EventCode::kWarnTimeUnreliable);
}

/// @brief Пока часы недостоверны и сеть есть, просить внеочередную сверку NTP.
///
/// @details Требование заказчика от 2026-11-21: если часы не восстановились за
/// карантин, автоматика либо останавливается, либо берёт время по сети. Сеть и есть
/// второй источник: SNTP отдаёт эталон неблокирующе, а `applyReference()` сразу
/// пишет его в RTC — после этого автоматика снова работает по расписанию.
void rescueTime(uint32_t now_ms) {
  static bool requested = false;
  static uint32_t last_request_ms = 0;

  if (!g_time.isSuspect() || !g_wifi.isConnected()) {
    requested = false;
    return;
  }
  if (requested && (uint32_t)(now_ms - last_request_ms) < kTimeRescueIntervalMs) {
    return;
  }
  requested = true;
  last_request_ms = now_ms;
  g_ntp.requestSync();
}

/// @brief Прочитать источник времени по расписанию.
///
/// @details Часы обязаны идти: без периодического чтения время стоит на месте,
/// и расписания автоматики работают по застывшему моменту.
void updateTime(uint32_t now_ms) {
  static uint32_t last_refresh_ms = 0;
  if ((uint32_t)(now_ms - last_refresh_ms) < kTimeRefreshMs) {
    return;
  }
  last_refresh_ms = now_ms;
  g_time.refresh(now_ms);
}

/// @brief Скопировать текст в буфер с завершающим нулём.
///
/// @details `strncpy` не гарантирует нуль при усечении, а `String` в прошивке
/// запрещён (AGENTS.md §3).
void copyText(char* destination, size_t capacity, const char* source) {
  if (destination == nullptr || capacity == 0) {
    return;
  }
  size_t index = 0;
  if (source != nullptr) {
    while (index + 1 < capacity && source[index] != '\0') {
      destination[index] = source[index];
      ++index;
    }
  }
  destination[index] = '\0';
}

/// @brief Execute one update mailbox command in the control loop.
///
/// @details HTTP never calls PIN, signature, OTA or safety code directly. This
/// function is the only owner of the update state machine and runs after the
/// current safety decision and relay application have been computed.
void handleUpdateCommand() {
  if (!g_update_box.take(g_update_command)) {
    return;
  }

  g_update_result = hydro::update::UpdateResult{};
  g_update_result.sequence = g_update_command.sequence;
  g_update_result.open_status = hydro::update::SessionOpenStatus::kStorageError;
  g_update_result.write_status = hydro::update::ImageWriteStatus::kNoSession;
  g_update_result.commit_status = hydro::update::CommitStatus::kNoSession;

  switch (g_update_command.type) {
    case hydro::update::UpdateCommandType::kOpen: {
      hydro::update::ControllerIdentity current{};
      copyText(current.model, sizeof(current.model), "Piranha ESP32 v2");
      copyText(current.hardware_revision, sizeof(current.hardware_revision), "v2");
      copyText(current.firmware_version, sizeof(current.firmware_version), hydro::kFirmwareVersion);
      current.update_protocol_version = 1;
      if (!hydro::update::parseControllerManifest(g_update_command.manifest_json,
                                                  g_update_command.signature_base64,
                                                  g_update_manifest)) {
        g_update_result.open_status = hydro::update::SessionOpenStatus::kManifestInvalid;
        break;
      }
      g_update_result.open_status = g_update_session.open(
          g_update_command.pin, std::strlen(g_update_command.pin), g_update_command.now_ms,
          g_update_manifest, current, g_update_sink.maxImageSize(), g_update_result.session);
      g_update_result.accepted =
          g_update_result.open_status == hydro::update::SessionOpenStatus::kAccepted;
      break;
    }
    case hydro::update::UpdateCommandType::kWrite:
      g_update_result.write_status =
          g_update_session.write(g_update_command.session_id, g_update_command.now_ms,
                                 g_update_command.chunk, g_update_command.chunk_length);
      g_update_result.accepted =
          g_update_result.write_status == hydro::update::ImageWriteStatus::kAccepted;
      break;
    case hydro::update::UpdateCommandType::kStatus:
      g_update_result.accepted = g_update_session.status(
          g_update_command.session_id, g_update_command.now_ms, g_update_result.status);
      break;
    case hydro::update::UpdateCommandType::kCommit:
      g_update_result.commit_status =
          g_update_session.commit(g_update_command.session_id, g_update_command.now_ms);
      g_update_result.accepted =
          g_update_result.commit_status == hydro::update::CommitStatus::kCommitted;
      if (g_update_result.accepted) {
        g_update_restart_pending = true;
      }
      break;
    case hydro::update::UpdateCommandType::kCancel:
      g_update_result.accepted = g_update_session.cancel(g_update_command.session_id);
      break;
  }
  g_update_box.publishResult(g_update_result);
}

/// @brief Завершить строку заводской команды PIN без вывода открытого PIN.
void finishPinProvisionLine(uint32_t now_ms) {
  if (g_pin_provision_length == 0 && !g_pin_provision_overflow) {
    return;
  }

  if (!g_pin_provision_overflow && std::strcmp(g_pin_provision_line, "WIFI_SETUP") == 0) {
    g_wifi.startProvisioning(now_ms);
    Serial.println(F("[wifi] provisioning AP started"));
    std::memset(g_pin_provision_line, 0, sizeof(g_pin_provision_line));
    g_pin_provision_length = 0;
    return;
  }
  if (!g_pin_provision_overflow && std::strcmp(g_pin_provision_line, "WIFI_RESET") == 0) {
    hydro::net::setWifiDefaults(g_wifi_settings);
    const bool erased = g_wifi_settings_store.erase();
    const bool written = g_wifi_settings_store.write(g_wifi_settings);
    g_wifi.applySettings(g_wifi_settings, now_ms);
    Serial.println(erased && written ? F("[wifi] profiles erased; provisioning AP started")
                                     : F("[wifi] profile reset storage failed"));
    std::memset(g_pin_provision_line, 0, sizeof(g_pin_provision_line));
    g_pin_provision_length = 0;
    return;
  }

  if (!g_update_credentials_ready) {
    Serial.println(F("[update] PIN storage unavailable; PIN command ignored"));
    std::memset(g_pin_provision_line, 0, sizeof(g_pin_provision_line));
    g_pin_provision_length = 0;
    g_pin_provision_overflow = false;
    return;
  }

  char current_pin[hydro::update::kPinLength + 1U] = {};
  char new_pin[hydro::update::kPinLength + 1U] = {};
  const bool already_provisioned = g_update_credentials.hasProvisionedPin();
  const hydro::update::PinProvisionParseStatus provision_status =
      g_pin_provision_overflow
          ? hydro::update::PinProvisionParseStatus::kInvalidFormat
          : hydro::update::parsePinProvisionCommand(g_pin_provision_line, g_pin_provision_length,
                                                    new_pin, sizeof(new_pin));
  const hydro::update::PinProvisionParseStatus change_status =
      g_pin_provision_overflow ? hydro::update::PinProvisionParseStatus::kInvalidFormat
                               : hydro::update::parsePinChangeCommand(
                                     g_pin_provision_line, g_pin_provision_length, current_pin,
                                     sizeof(current_pin), new_pin, sizeof(new_pin));

  if (!already_provisioned &&
      provision_status == hydro::update::PinProvisionParseStatus::kAccepted &&
      g_update_credentials.provision(new_pin, hydro::update::kPinLength)) {
    Serial.println(F("[update] PIN provisioned"));
  } else if (already_provisioned &&
             change_status == hydro::update::PinProvisionParseStatus::kAccepted) {
    const hydro::update::PinAuthStatus auth_status =
        g_update_pin.authenticate(current_pin, hydro::update::kPinLength, now_ms);
    if (auth_status == hydro::update::PinAuthStatus::kAccepted &&
        g_update_credentials.replacePin(new_pin, hydro::update::kPinLength)) {
      Serial.println(F("[update] PIN changed"));
    } else {
      Serial.println(
          F("[update] PIN change failed; old PIN rejected, locked, or storage unavailable"));
    }
  } else {
    Serial.println(already_provisioned
                       ? F("[update] invalid PIN command; use CHANGE_UPDATE_PIN <old> <new>")
                       : F("[update] invalid PIN command; use SET_UPDATE_PIN <6 digits>"));
  }

  std::memset(current_pin, 0, sizeof(current_pin));
  std::memset(new_pin, 0, sizeof(new_pin));
  std::memset(g_pin_provision_line, 0, sizeof(g_pin_provision_line));
  g_pin_provision_length = 0;
  g_pin_provision_overflow = false;
}

/// @brief Прочитать заводскую команду PIN без блокировки управляющего цикла.
///
/// @details До provisioning принимается только команда установки; после
/// provisioning — только команда смены с проверкой старого PIN.
void handlePinProvisioning() {
  while (Serial.available() > 0) {
    const int received = Serial.read();
    if (received == '\r' || received == '\n') {
      finishPinProvisionLine(millis());
      continue;
    }
    if (g_pin_provision_overflow) {
      continue;
    }
    if (g_pin_provision_length + 1U >= sizeof(g_pin_provision_line)) {
      g_pin_provision_overflow = true;
      continue;
    }
    g_pin_provision_line[g_pin_provision_length++] = static_cast<char>(received);
  }
}

/// @brief Собрать снимок состояния для веб-интерфейса (план §P9.2).
///
/// @details Снимок собирается в цикле управления: задача веба не имеет права
/// читать датчики, реле, время и настройки напрямую (AGENTS.md §10.4). Всё, что
/// видит браузер, прошло через эту функцию.
hydro::web::StatusSnapshot buildStatusSnapshot(uint32_t now_ms) {
  hydro::web::StatusSnapshot snapshot{};

  copyText(snapshot.firmware, sizeof(snapshot.firmware), hydro::kFirmwareVersion);
  copyText(snapshot.web_version, sizeof(snapshot.web_version), hydro::kWebVersion);
  snapshot.uptime_ms = now_ms;
  snapshot.heap_free = esp_get_free_heap_size();
  snapshot.heap_min_free = esp_get_minimum_free_heap_size();
  snapshot.reset_reason = static_cast<uint8_t>(esp_reset_reason());

  const hydro::time::DateTime local = g_time.localTime();
  snapshot.time_reliable = g_time.isReliable();
  snapshot.time_status = g_time.lastStatus();
  snapshot.time_suspect = g_time.isSuspect();
  snapshot.time_network_fallback = g_time.isNetworkFallback();
  snapshot.time_grace_remaining_ms = g_time.graceRemainingMs(now_ms);
  snapshot.year = local.year;
  snapshot.month = local.month;
  snapshot.day = local.day;
  snapshot.hour = local.hour;
  snapshot.minute = local.minute;
  snapshot.second = local.second;
  snapshot.utc_offset_minutes = g_time.utcOffsetMinutes();

  // Время источника и последняя сетевая сверка. Показываются отдельно от
  // времени автоматики: расхождение RTC и сети — признак ухода часов.
  const hydro::time::DateTime unset = {0, 0, 0, 0, 0, 0};
  snapshot.has_rtc_time = g_time.hasRtcValue();
  const hydro::time::DateTime rtc_raw = g_time.hasRtcValue() ? g_time.rtcValue() : unset;
  snapshot.rtc_time_valid = g_time.hasRtcValue() && hydro::time::isValid(rtc_raw);
  const hydro::time::DateTime rtc_local =
      hydro::time::addMinutes(rtc_raw, g_time.utcOffsetMinutes());
  snapshot.rtc_year = rtc_local.year;
  snapshot.rtc_month = rtc_local.month;
  snapshot.rtc_day = rtc_local.day;
  snapshot.rtc_hour = rtc_local.hour;
  snapshot.rtc_minute = rtc_local.minute;
  snapshot.rtc_second = rtc_local.second;

  snapshot.has_network_time = g_time.hasReference();
  const hydro::time::DateTime net_raw = g_time.hasReference() ? g_time.referenceValue() : unset;
  const hydro::time::DateTime net_local =
      hydro::time::addMinutes(net_raw, g_time.utcOffsetMinutes());
  snapshot.net_year = net_local.year;
  snapshot.net_month = net_local.month;
  snapshot.net_day = net_local.day;
  snapshot.net_hour = net_local.hour;
  snapshot.net_minute = net_local.minute;
  snapshot.net_second = net_local.second;
  snapshot.time_delta_seconds = g_time.referenceDeltaSeconds();
  snapshot.time_current_delta_seconds = g_time.currentDeltaSeconds();
  snapshot.time_syncs = g_time.referenceCount();
  snapshot.rtc_write_failures = g_time.rtcWriteFailureCount();

  const hydro::sensors::SensorSnapshot& sensors = g_sensors.snapshot();
  snapshot.temperature_status = sensors.temperature_status;
  snapshot.temperature_c10 = sensors.temperature_c10;
  snapshot.temperature_suspect = sensors.temperature_suspect;
  snapshot.temperature_grace_remaining_ms = g_sensors.graceRemainingMs(now_ms);
  snapshot.temperature_updates = sensors.temperature_updates;
  // Состояние шины берётся у адаптера: только он знает про импульс присутствия.
  snapshot.temperature_bus = g_temperature_sensor.busState();
  snapshot.temperature_devices = g_temperature_sensor.deviceCount();
  snapshot.temperature_line_state = g_temperature_sensor.lineState();
  snapshot.temperature_pin = hydro::io::Ds18b20Sensor::kPin;
  snapshot.temperature_reset_tries = g_temperature_sensor.resetTries();
  snapshot.temperature_reset_hits = g_temperature_sensor.resetHits();
  snapshot.temperature_search_fails = g_temperature_sensor.searchFails();
  snapshot.temperature_recovery_attempts = g_temperature_sensor.recoveryAttempts();
  snapshot.temperature_recovery_successes = g_temperature_sensor.recoverySuccesses();
  snapshot.temperature_direct_reads = g_temperature_sensor.directReads();
  snapshot.temperature_direct_hits = g_temperature_sensor.directHits();
  snapshot.temperature_line_wiring = g_temperature_sensor.lineWiring();
  snapshot.temperature_parasite = g_temperature_sensor.parasite();
  for (uint8_t index = 0; index < 9; ++index) {
    snapshot.temperature_scratchpad[index] = g_temperature_sensor.lastScratchpad()[index];
  }
  const hydro::sensors::ClimateSnapshot& climate = g_aht10_sensor.snapshot();
  snapshot.climate_status = climate.status;
  snapshot.climate_temperature_c10 = climate.temperature_c10;
  snapshot.climate_humidity_centi_percent = climate.humidity_centi_percent;
  snapshot.climate_suspect = climate.suspect;
  snapshot.climate_grace_remaining_ms = g_aht10_sensor.snapshot().grace_remaining_ms;
  snapshot.climate_reads = climate.reads;
  snapshot.climate_updates = climate.updates;
  snapshot.climate_failures = climate.failures;
  snapshot.climate_present = g_aht10_sensor.present();
  snapshot.i2c_mask = sensors.i2c.present_mask;
  snapshot.i2c_critical = sensors.critical_failure;
  snapshot.i2c_polls = sensors.i2c_polls;
  snapshot.water_quality = g_water_quality_sensor.snapshot();

  // Применённое состояние, а не команда: у компрессора НЗ-контакт, поэтому
  // значение команды о состоянии нагрузки ничего не говорит (AGENTS.md §9.3.3).
  const hydro::relays::LoadDemand& applied = g_relays.applied();
  snapshot.load_light = applied.light == hydro::relays::LoadState::kOn;
  snapshot.load_heater = applied.heater == hydro::relays::LoadState::kOn;
  snapshot.load_fans = applied.fans == hydro::relays::LoadState::kOn;
  snapshot.load_compressor = applied.compressor == hydro::relays::LoadState::kOn;
  snapshot.load_pump_pwm = applied.pump_pwm;

  const hydro::automation::AutomationStatus& automation = g_automation.status();
  // Внутри автоматики стадии индексируются с нуля, наружный контракт — с 1.
  snapshot.stage = static_cast<uint8_t>(automation.stage + 1U);
  snapshot.stage_day = automation.day_number;
  snapshot.calendar_used = automation.calendar_used;
  snapshot.water_window_open = automation.window_open;
  snapshot.night = automation.night;
  snapshot.pump_phase = automation.pump_phase;
  snapshot.pump_held = automation.pump_held;
  snapshot.pump_manual = automation.pump_manual;
  snapshot.pump_starts_total = automation.pump_starts_total;
  snapshot.pump_starts_window = automation.pump_starts_window;
  snapshot.pump_starts_today = automation.pump_starts_today;
  snapshot.pump_remaining_ms = automation.pump_remaining_ms;
  snapshot.pump_elapsed_ms = automation.pump_elapsed_ms;
  snapshot.pump_phase_total_ms = automation.pump_phase_total_ms;
  snapshot.pump_run_seconds = automation.pump_run_seconds;
  snapshot.pump_pause_minutes = automation.pump_pause_minutes;
  snapshot.pump_last_pause_ms = automation.pump_last_pause_ms;
  snapshot.pump_last_run_ms = automation.pump_last_run_ms;
  snapshot.heater_pause_remaining_ms = automation.heater_pause_remaining_ms;
  snapshot.heater_on_elapsed_ms = automation.heater_on_elapsed_ms;
  snapshot.heater_on_total_ms = automation.heater_on_total_ms;
  snapshot.heater_on_count = automation.heater_on_count;
  snapshot.heater_min_pause_s = automation.heater_min_pause_s;
  snapshot.fan_phase_remaining_ms = automation.fan_phase_remaining_ms;
  snapshot.fan_phase_elapsed_ms = automation.fan_phase_elapsed_ms;
  snapshot.fan_phase_total_ms = automation.fan_phase_total_ms;
  snapshot.fan_on_seconds = automation.fan_on_seconds;
  snapshot.fan_off_seconds = automation.fan_off_seconds;
  snapshot.fan_mode = automation.fan_mode;
  snapshot.hold_remaining_ms = automation.hold_remaining_ms;

  const hydro::safety::SafetyVerdict& verdict = g_safety.verdict();
  snapshot.alarm_low_level = verdict.low_level_latched;
  snapshot.overflow = verdict.overflow;
  // Сырые уровни читаются тем же способом, что и логика: расхождения между
  // строкой «вход» и строкой «сработал» показывают ошибку полярности.
  snapshot.float_min_raw_high = g_floats.rawLevelHighMin();
  snapshot.float_max_raw_high = g_floats.rawLevelHighMax();
  snapshot.float_min_triggered =
      hydro::safety::isFloatActive(snapshot.float_min_raw_high, g_min_active_high);
  snapshot.float_max_triggered =
      hydro::safety::isFloatActive(snapshot.float_max_raw_high, g_max_active_high);
  snapshot.float_min_active_high = g_min_active_high;
  snapshot.float_max_active_high = g_max_active_high;
  snapshot.float_min_wiring = g_floats.wiringMin();
  snapshot.float_max_wiring = g_floats.wiringMax();
  snapshot.pump_allowed = verdict.pump_allowed;
  snapshot.heater_allowed = verdict.heater_allowed;
  snapshot.watering_allowed = verdict.watering_allowed;
  snapshot.loads_safe_required = verdict.loads_safe_required;

  snapshot.wifi_connected = g_wifi.isConnected();
  snapshot.wifi_state = g_wifi.state();
  snapshot.wifi_attempt = g_wifi.attempt();
  snapshot.wifi_rssi = static_cast<int16_t>(g_wifi.rssi());
  copyText(snapshot.ip, sizeof(snapshot.ip), g_wifi.ipAddress());
  copyText(snapshot.ssid, sizeof(snapshot.ssid), g_wifi.currentSsid());
  snapshot.link_connects = g_link.connectCount();
  snapshot.link_disconnects = g_link.disconnectCount();
  snapshot.link_last_outage_ms = g_link.lastOutageMs();
  snapshot.link_longest_outage_ms = g_link.longestOutageMs();
  hydro::net::WifiPublicState wifi_public{};
  g_wifi.copyPublicState(wifi_public);
  snapshot.wifi_provisioning = wifi_public.provisioning;
  snapshot.wifi_ap_password_is_default = wifi_public.ap_password_is_default;
  snapshot.wifi_profile_count = wifi_public.profile_count;
  copyText(snapshot.wifi_ap_ssid, sizeof(snapshot.wifi_ap_ssid), wifi_public.ap_ssid);
  for (uint8_t index = 0; index < hydro::net::kWifiMaxProfiles; ++index) {
    copyText(snapshot.wifi_profile_ssids[index], sizeof(snapshot.wifi_profile_ssids[index]),
             wifi_public.profile_ssids[index]);
  }

  const hydro::mqtt::MqttSettings& mqtt_settings = g_mqtt_settings.current();
  snapshot.mqtt.state = g_mqtt.state();
  snapshot.mqtt.enabled = mqtt_settings.enabled;
  snapshot.mqtt.has_password = mqtt_settings.password[0] != '\0';
  snapshot.mqtt.port = mqtt_settings.port;
  snapshot.mqtt.reconnects = g_mqtt.reconnects();
  snapshot.mqtt.publish_failures = g_mqtt.publishFailures();
  snapshot.mqtt.last_publish_ms = g_mqtt.lastPublishMs();
  snapshot.mqtt.last_connect_error = g_mqtt.lastConnectError();
  snapshot.mqtt.last_tls_error = g_mqtt.lastTlsError();
  copyText(snapshot.mqtt.host, sizeof(snapshot.mqtt.host), mqtt_settings.host);
  copyText(snapshot.mqtt.username, sizeof(snapshot.mqtt.username), mqtt_settings.username);
  copyText(snapshot.mqtt.device_id, sizeof(snapshot.mqtt.device_id), mqtt_settings.device_id);
  copyText(snapshot.mqtt.root_topic, sizeof(snapshot.mqtt.root_topic), mqtt_settings.root_topic);

  snapshot.log_accepted = g_log.ring().acceptedTotal();
  snapshot.log_dropped = g_log.ring().overwrittenTotal();
  snapshot.log_suppressed = g_log.suppressedTotal();

  // Размер файла и свободное место измеряются раз в 5 секунд: открытие файла на
  // каждом проходе цикла — лишняя работа для Flash.
  static uint32_t cached_file_bytes = 0;
  static uint32_t cached_fs_free = 0;
  static uint32_t measured_ms = 0;
  if (static_cast<uint32_t>(now_ms - measured_ms) >= 5000U) {
    measured_ms = now_ms;
    cached_file_bytes = g_journal.bytes();
    cached_fs_free = g_journal.freeBytes();
  }
  snapshot.log_file_bytes = cached_file_bytes;
  snapshot.fs_free_bytes = cached_fs_free;
  snapshot.log_file_dropped = g_file_sink.droppedRecords();
  snapshot.log_file_rotations = g_file_sink.rotationCount();

  snapshot.web_requests = g_web.requestCount();
  snapshot.web_truncated = g_web.truncationCount();
  copyText(snapshot.web_last_client, sizeof(snapshot.web_last_client), g_web.lastClientIp());
  snapshot.led_on = g_led.isOn();

  snapshot.settings = g_settings.current();

  // Сервисный режим: разрешения считаются той же функцией, что исполняет
  // команды, поэтому страница не может обещать недоступное.
  snapshot.service.active = g_service.active();
  snapshot.service.remaining_ms = g_service.remainingMs(now_ms);
  const bool temperature_ok = sensors.temperature_status == hydro::sensors::TempStatus::kOk;
  for (uint8_t index = 0; index < hydro::service::kServiceChannelCount; ++index) {
    const hydro::service::ServiceChannel channel =
        static_cast<hydro::service::ServiceChannel>(index);
    const hydro::service::Permission permission = hydro::service::checkChannel(
        channel, verdict, temperature_ok, snapshot.settings.pump_pwm_level);
    snapshot.service.channel_on[index] = g_service.isOn(channel);
    snapshot.service.channel_allowed[index] = permission.allowed;
    snapshot.service.channel_reason[index] = permission.reason;
  }
  snapshot.service.pending_commands = g_service_box.pendingCount();
  snapshot.service.commands_total = g_service_commands;
  snapshot.service.refused_total = g_service_refused;
  const hydro::service::Permission manual_permission = hydro::service::checkManualWatering(
      verdict, automation.window_open, automation.hold_remaining_ms > 0, g_service.active(),
      automation.pump_phase == hydro::pump::PumpPhase::kRunning, snapshot.settings.pump_pwm_level,
      automation.pump_run_seconds);
  snapshot.service.manual_watering_allowed = manual_permission.allowed;
  snapshot.service.manual_watering_reason = manual_permission.reason;
  return snapshot;
}

/// @brief Применить действующие настройки к подсистемам.
///
/// @details Вызывается после успешной записи нового набора. Менеджер настроек
/// меняет только своё содержимое; подсистемы узнают о нём отсюда, поэтому
/// порядок «применить в одном месте» сохраняется.
void applyRuntimeSettings() {
  const hydro::settings::Settings& current = g_settings.current();
  g_automation.configure(current);
  g_floats.begin(current.float_min_polarity, current.float_max_polarity);
  applyFloatPolarity();
  g_time.setUtcOffsetMinutes(current.utc_offset_minutes);

  // Частота ШИМ задаётся модулю 0x10 отдельной командой. begin() заново
  // инициализирует модули и переводит нагрузки в безопасное состояние; цикл
  // восстановит требуемое состояние на этом же проходе.
  if (g_relays.pwmFrequency() != hydro::relays::clampPwmFrequency(current.pump_pwm_freq_hz)) {
    g_relays.begin(current.pump_pwm_freq_hz);
  }
}

/// @brief Результат последней заявки, ждущий подтверждения вебу.
struct PendingSettingsResult {
  bool active;
  hydro::web::SettingsResult result;
};

/// @brief Result of the latest MQTT settings request, waiting for status publish.
struct PendingMqttResult {
  bool active;
  hydro::web::MqttResult result;
};

PendingMqttResult g_pending_mqtt_result = {
    false, {0, hydro::mqtt::ApplyStatus::kApplied, hydro::mqtt::FieldId::kNone}};

PendingSettingsResult g_pending_result = {
    false, {0, hydro::settings::ApplyStatus::kApplied, hydro::settings::FieldId::kNone}};

struct PendingWifiResult {
  bool active;
  hydro::web::WifiResult result;
};

PendingWifiResult g_pending_wifi_result = {
    false, {0, hydro::web::WifiApplyStatus::kApplied, hydro::net::WifiValidationError::kNone}};

struct PendingWaterQualityResult {
  bool active;
  hydro::web::WaterQualityCalibrationResult result;
};

PendingWaterQualityResult g_pending_water_quality_result = {
    false, {0, hydro::web::WaterQualityCalibrationStatus::kAccepted}};

/// @brief Забрать заявку на настройки и применить её.
///
/// @details Заявку применяет цикл управления, а не задача веба: настройки
/// влияют на автоматику, поплавки, часы и реле, поэтому менять их из второй
/// задачи нельзя (AGENTS.md §10.4).
///
/// Результат публикуется отдельно, после публикации снимка состояния: тогда
/// браузер, получив подтверждение, гарантированно увидит новые значения на
/// странице.
void handleSettingsRequest() {
  hydro::settings::Settings candidate{};
  uint32_t sequence = 0;
  if (!g_settings_box.take(candidate, sequence)) {
    return;
  }

  const hydro::settings::ApplyStatus status = g_settings.apply(candidate);
  const uint32_t now_ms = millis();

  switch (status) {
    case hydro::settings::ApplyStatus::kApplied:
      applyRuntimeSettings();
      g_log.log(now_ms, hydro::log::EventCode::kSettingsSaved);
      Serial.println(F("[settings] saved from web, applied"));
      break;
    case hydro::settings::ApplyStatus::kUnchanged:
      g_log.log(now_ms, hydro::log::EventCode::kSettingsUnchanged);
      break;
    case hydro::settings::ApplyStatus::kRejected: {
      const hydro::settings::FieldId field = g_settings.lastRejectedField();
      g_log.log(now_ms, hydro::log::EventCode::kSettingsFieldRejected, static_cast<int16_t>(field));
      Serial.printf(F("[settings] web request rejected at %s\n"),
                    hydro::settings::fieldName(field));
      break;
    }
    case hydro::settings::ApplyStatus::kSaveFailed:
      g_log.log(now_ms, hydro::log::EventCode::kSettingsSaveFailed);
      Serial.println(F("[settings] web request valid, but NVS write failed"));
      break;
  }

  g_pending_result.active = true;
  g_pending_result.result.sequence = sequence;
  g_pending_result.result.status = status;
  g_pending_result.result.field = g_settings.lastRejectedField();
}

/// @brief Подтвердить заявку вебу после публикации снимка.
void publishSettingsResult() {
  if (!g_pending_result.active) {
    return;
  }
  g_pending_result.active = false;
  g_settings_box.publishResult(g_pending_result.result);
}

/// @brief Забрать и запустить заявку на этап калибровки pH/TDS.
void handleWaterQualityRequest() {
  hydro::web::WaterQualityCalibrationCommand command{};
  uint32_t sequence = 0;
  if (!g_water_quality_box.take(command, sequence)) {
    return;
  }

  const bool accepted =
      g_water_quality_sensor.startCalibration(command.channel, command.stage, command.value);
  g_pending_water_quality_result.active = true;
  g_pending_water_quality_result.result.sequence = sequence;
  g_pending_water_quality_result.result.status =
      accepted ? hydro::web::WaterQualityCalibrationStatus::kAccepted
               : hydro::web::WaterQualityCalibrationStatus::kRejected;
  Serial.printf(F("[sensors] water-quality calibration %s, channel=%u, stage=%u\n"),
                accepted ? "started" : "rejected", static_cast<unsigned>(command.channel),
                static_cast<unsigned>(command.stage));
}

/// @brief Подтвердить заявку калибровки после публикации снимка.
void publishWaterQualityResult() {
  if (!g_pending_water_quality_result.active) {
    return;
  }
  g_pending_water_quality_result.active = false;
  g_water_quality_box.publishResult(g_pending_water_quality_result.result);
}

/// @brief Применить заявку сети только в управляющем цикле.
void handleWifiSettingsRequest() {
  hydro::web::WifiSettingsForm form{};
  uint32_t sequence = 0;
  if (!g_wifi_box.take(form, sequence)) {
    return;
  }
  hydro::net::WifiSettings candidate{};
  hydro::net::WifiValidationError error = hydro::net::WifiValidationError::kNone;
  hydro::web::WifiResult result{};
  result.sequence = sequence;
  if (!hydro::web::applyWifiForm(form, g_wifi_settings, candidate, error)) {
    result.status = hydro::web::WifiApplyStatus::kRejected;
    result.error = error;
  } else if (hydro::net::equalWifiSettings(candidate, g_wifi_settings)) {
    result.status = hydro::web::WifiApplyStatus::kUnchanged;
  } else if (!g_wifi_settings_store.write(candidate)) {
    result.status = hydro::web::WifiApplyStatus::kSaveFailed;
  } else {
    g_wifi_settings = candidate;
    g_wifi.applySettings(g_wifi_settings, millis());
    result.status = hydro::web::WifiApplyStatus::kApplied;
    Serial.println(F("[wifi] settings saved from web"));
  }
  g_pending_wifi_result.active = true;
  g_pending_wifi_result.result = result;
}

/// @brief Подтвердить заявку Wi-Fi после публикации нового снимка.
void publishWifiResult() {
  if (!g_pending_wifi_result.active) {
    return;
  }
  g_pending_wifi_result.active = false;
  g_wifi_box.publishResult(g_pending_wifi_result.result);
}

/// @brief Take and apply MQTT settings in the control loop.
void handleMqttSettingsRequest() {
  hydro::mqtt::MqttSettings candidate{};
  uint32_t sequence = 0;
  if (!g_mqtt_box.take(candidate, sequence)) {
    return;
  }
  const hydro::mqtt::ApplyStatus status = g_mqtt_settings.apply(candidate);
  if (status == hydro::mqtt::ApplyStatus::kApplied ||
      status == hydro::mqtt::ApplyStatus::kUnchanged) {
    g_mqtt.applySettings(g_mqtt_settings.current());
    Serial.printf(F("[mqtt] web settings %s\n"),
                  status == hydro::mqtt::ApplyStatus::kApplied ? "saved" : "unchanged");
  } else if (status == hydro::mqtt::ApplyStatus::kRejected) {
    Serial.printf(F("[mqtt] web settings rejected at %s\n"),
                  hydro::mqtt::fieldName(g_mqtt_settings.lastRejectedField()));
  } else {
    Serial.println(F("[mqtt] web settings write failed"));
  }
  g_pending_mqtt_result.active = true;
  g_pending_mqtt_result.result.sequence = sequence;
  g_pending_mqtt_result.result.status = status;
  g_pending_mqtt_result.result.field = g_mqtt_settings.lastRejectedField();
}

/// @brief Confirm MQTT settings after the new status snapshot is published.
void publishMqttResult() {
  if (!g_pending_mqtt_result.active) {
    return;
  }
  g_pending_mqtt_result.active = false;
  g_mqtt_box.publishResult(g_pending_mqtt_result.result);
}

/// @brief Результаты сервисных команд, ждущие подтверждения вебу.
///
/// @details Публикуются после снимка состояния: браузер, получив подтверждение,
/// обязан увидеть новое состояние канала на странице.
hydro::web::ServiceResult g_pending_service[hydro::web::ServiceMailbox::kCapacity];
uint8_t g_pending_service_count = 0;

void rememberServiceResult(const hydro::web::ServiceResult& result) {
  if (g_pending_service_count < hydro::web::ServiceMailbox::kCapacity) {
    g_pending_service[g_pending_service_count] = result;
    ++g_pending_service_count;
    return;
  }
  // Очередь подтверждений полна — отдаём сразу, чтобы веб не ждал впустую.
  g_service_box.publishResult(result);
}

/// @brief Исполнить команды сервисного режима.
///
/// @details Команды исполняет цикл управления, а не задача веба: включение
/// канала меняет реле и должно происходить в том же потоке, что и остальное
/// управление (AGENTS.md §10.4).
///
/// Разрешение проверяется той же функцией `checkChannel()`, что показывает
/// страницу. Поэтому кнопка, выглядящая доступной, действительно сработает, а
/// заблокированная — не включит канал даже при прямом запросе.
void handleServiceCommands(uint32_t now_ms) {
  const hydro::safety::SafetyVerdict& verdict = g_safety.verdict();
  const bool temperature_valid =
      g_sensors.snapshot().temperature_status == hydro::sensors::TempStatus::kOk;
  const uint16_t pump_level = g_settings.current().pump_pwm_level;

  hydro::web::ServiceCommand command{};
  while (g_service_box.take(command)) {
    hydro::web::ServiceResult result{command.sequence, true, hydro::service::DenyReason::kNone};
    ++g_service_commands;

    switch (command.action) {
      case hydro::web::ServiceAction::kExit:
        g_service.exit();
        g_log.log(now_ms, hydro::log::EventCode::kServiceExited);
        Serial.println(F("[service] session finished by operator"));
        break;

      case hydro::web::ServiceAction::kManualWatering: {
        const hydro::automation::AutomationStatus& automation = g_automation.status();
        const hydro::service::Permission permission = hydro::service::checkManualWatering(
            verdict, automation.window_open, automation.hold_remaining_ms > 0, g_service.active(),
            automation.pump_phase == hydro::pump::PumpPhase::kRunning, pump_level,
            automation.pump_run_seconds);
        if (!permission.allowed || !g_automation.startManualWatering(now_ms)) {
          result.accepted = false;
          result.reason = permission.allowed ? hydro::service::DenyReason::kPumpAlreadyRunning
                                             : permission.reason;
          ++g_service_refused;
          g_log.log(now_ms, hydro::log::EventCode::kServiceDenied,
                    static_cast<int16_t>(command.channel));
          Serial.printf(F("[service] manual watering DENIED: %s\\n"),
                        hydro::service::denyReasonText(result.reason));
          break;
        }
        g_log.log(now_ms, hydro::log::EventCode::kServiceManualWatering,
                  static_cast<int16_t>(automation.pump_run_seconds));
        Serial.printf(F("[service] manual watering started for %u s\\n"),
                      static_cast<unsigned>(automation.pump_run_seconds));
        break;
      }

      case hydro::web::ServiceAction::kAllOff:
        g_service.allOff();
        g_log.log(now_ms, hydro::log::EventCode::kServiceAllOff);
        Serial.println(F("[service] all channels off"));
        break;

      case hydro::web::ServiceAction::kReboot:
        // Перезагрузка: снимаем каналы, пишем в журнал, сбрасываем пакет на
        // Flash и уходим в рестарт. Ответ вебу уже отправлен (см. WebServer).
        Serial.println(F("[service] reboot requested"));
        g_service.allOff();
        g_log.log(now_ms, hydro::log::EventCode::kServiceReboot);
        g_file_sink.flushNow();
        delay(100);
        ESP.restart();
        break;

      case hydro::web::ServiceAction::kSetChannel: {
        const int16_t channel_index = static_cast<int16_t>(command.channel);
        if (!command.on) {
          g_service.setChannel(command.channel, false);
          g_log.log(now_ms, hydro::log::EventCode::kServiceOff, channel_index);
          Serial.printf(F("[service] %s off\n"), hydro::service::channelName(command.channel));
          break;
        }

        const hydro::service::Permission permission =
            hydro::service::checkChannel(command.channel, verdict, temperature_valid, pump_level);
        if (!permission.allowed) {
          result.accepted = false;
          result.reason = permission.reason;
          ++g_service_refused;
          g_log.log(now_ms, hydro::log::EventCode::kServiceDenied, channel_index);
          Serial.printf(F("[service] %s DENIED: %s\n"),
                        hydro::service::channelName(command.channel),
                        hydro::service::denyReasonText(permission.reason));
          break;
        }

        const bool was_active = g_service.active();
        g_service.begin(now_ms);  // Команда оператора продлевает сеанс.
        if (!was_active) {
          g_log.log(now_ms, hydro::log::EventCode::kServiceStarted);
          Serial.println(F("[service] session started, manual control"));
        }
        g_service.setChannel(command.channel, true);
        g_log.log(now_ms, hydro::log::EventCode::kServiceOn, channel_index);
        Serial.printf(F("[service] %s on (pump level %u)\n"),
                      hydro::service::channelName(command.channel),
                      static_cast<unsigned>(pump_level));
        break;
      }
    }

    rememberServiceResult(result);
  }
}

/// @brief Подтвердить сервисные команды вебу после публикации снимка.
void publishServiceResults() {
  for (uint8_t index = 0; index < g_pending_service_count; ++index) {
    g_service_box.publishResult(g_pending_service[index]);
  }
  g_pending_service_count = 0;
}

/// @brief Обновить светодиод индикации.
///
/// @details Светодиод работает без сети: состояния берутся из правил защиты и
/// признака связи, а мигание считается от millis() (AGENTS.md §9.3.9).
void updateStatusLed(uint32_t now_ms) {
  const hydro::safety::SafetyVerdict& verdict = g_safety.verdict();
  const hydro::led::LedState state =
      hydro::led::selectState(verdict.low_level_latched, g_sensors.snapshot().critical_failure,
                              g_wifi.isConnected(), verdict.overflow);
  g_led.set(g_led_logic.update(now_ms, state));
}

/// @brief Дописать журнал в файл и сообщить о смене файла.
///
/// @details Пакетная запись: неполный пакет уходит по таймауту, поэтому редкие
/// события не теряются. Ротация фиксируется в журнале — иначе пропажу истории
/// нельзя было бы объяснить.
void updateJournalFile(uint32_t now_ms) {
  g_file_sink.flush(now_ms);

  static uint32_t reported_rotations = 0;
  const uint32_t rotations = g_file_sink.rotationCount();
  if (rotations == reported_rotations) {
    return;
  }
  reported_rotations = rotations;
  g_log.log(now_ms, hydro::log::EventCode::kLogFileRotated);
  Serial.println(F("[log] file rotated, previous kept as archive"));
}

#if defined(HYDRO_DIAG_WIFI_IMPACT)
/// @brief Опыт «влияет ли Wi-Fi на 1-Wire».
///
/// @details Чередует окна с радио и без него. На границе окна снимает дельты
/// счётчиков драйвера и пишет их в журнал: во время окна без радио плата
/// недоступна по сети, поэтому результат можно увидеть только после возврата
/// радио. Нагрев, полив и защита при этом работают как обычно.
void runWifiImpactProbe(uint32_t now_ms) {
  const hydro::diag::WifiImpactStep step = g_wifi_impact.update(now_ms);
  if (step.action == hydro::diag::WifiImpactAction::kNone) {
    return;
  }

  const uint32_t reads = g_temperature_sensor.directReads();
  const uint32_t hits = g_temperature_sensor.directHits();
  const uint32_t phase_reads = reads - g_impact_reads;
  const uint32_t phase_hits = hits - g_impact_hits;
  g_impact_reads = reads;
  g_impact_hits = hits;

  const int16_t per_mille = hydro::diag::hitRatePerMille(phase_reads, phase_hits);
  g_log.log(now_ms, hydro::log::EventCode::kDiagReads, logCount(phase_reads));
  g_log.log(now_ms, hydro::log::EventCode::kDiagHits, logCount(phase_hits));
  g_log.log(now_ms, hydro::log::EventCode::kDiagResult, per_mille);
  Serial.printf(F("[diag] phase %u: reads %lu, hits %lu, %d per mille\n"),
                static_cast<unsigned>(step.finished_phase), static_cast<unsigned long>(phase_reads),
                static_cast<unsigned long>(phase_hits), static_cast<int>(per_mille));

  switch (step.action) {
    case hydro::diag::WifiImpactAction::kSuspendWifi:
      // OTA привязан к прежнему адресу: гасим его, иначе после возврата сети
      // сервер не поднимется заново сам.
      g_ota.end();
      g_wifi.suspend();
      g_log.log(now_ms, hydro::log::EventCode::kDiagWifiOff);
      Serial.println(F("[diag] wifi off"));
      break;
    case hydro::diag::WifiImpactAction::kResumeWifi:
      g_wifi.resume(now_ms);
      g_log.log(now_ms, hydro::log::EventCode::kDiagWifiOn);
      Serial.println(F("[diag] wifi on"));
      break;
    case hydro::diag::WifiImpactAction::kFinished:
      // Последнее окно было без радио, поэтому вернуть его нужно здесь же:
      // иначе плата остаётся недоступной до перезагрузки (проверено на стенде
      // 2026-11-22 — именно так и случилось в первом прогоне).
      if (g_wifi.isSuspended()) {
        g_wifi.resume(now_ms);
        Serial.println(F("[diag] wifi restored"));
      }
      g_log.log(now_ms, hydro::log::EventCode::kDiagDone);
      Serial.println(F("[diag] finished"));
      break;
    case hydro::diag::WifiImpactAction::kNone:
      break;
  }
}
#endif

}  // namespace

void setup() {
  Serial.begin(115200);
  delay(100);  // Дать UART завершить инициализацию перед первым выводом.

  // Приёмники подключаются до первой записи: события запуска обязаны попасть
  // в журнал, иначе причина отказа окажется вне истории.
  g_log.addSink(&g_serial_sink);
  g_log.addSink(&g_telnet_log);

  // Файловый журнал монтируется до первой записи: иначе события запуска в файл
  // не попадут, а именно они отделяют сеансы после перезагрузки.
  const bool journal_mounted = g_journal.mount(true);
  if (journal_mounted && g_file_sink.begin()) {
    g_log.addSink(&g_file_sink);
  }
  g_telnet_log.setJournal(&g_log);
  g_ota.setJournal(&g_log);
  g_update_credentials_ready = g_update_credentials.begin(false);
  if (!g_update_credentials_ready) {
    Serial.println(F("[update] PIN storage unavailable, local update disabled"));
  } else if (!g_update_credentials.hasProvisionedPin()) {
    Serial.println(F("[update] PIN not provisioned; type SET_UPDATE_PIN <6 digits>"));
  } else {
    Serial.println(
        F("[update] PIN provisioned; USB change command is CHANGE_UPDATE_PIN <old> <new>"));
  }

  hydro::app::printBootReport();
  g_log.log(0, hydro::log::EventCode::kBoot);
  g_log.log(0, hydro::log::EventCode::kBootResetReason, static_cast<int16_t>(esp_reset_reason()));
  g_log.log(0, journal_mounted ? hydro::log::EventCode::kFsMounted
                               : hydro::log::EventCode::kFsMountFailed);

  loadSettings();
  loadMqttSettings();
  loadWifiSettings();
  initTime();
  initSensors();
  initRelays();
  initSafety();
  g_led.begin();
  g_automation.configure(g_settings.current());

  g_wifi.begin(g_wifi_settings, hydro::secrets::kHostname);
  g_mqtt.applySettings(g_mqtt_settings.current());
  if (!g_mqtt.begin()) {
    Serial.println(F("[mqtt] task creation failed, MQTT is disabled"));
  }

  if (!g_boot_validation_port.rollbackAvailable()) {
    Serial.println(F("[update] bootloader rollback is disabled; validation inactive"));
  } else if (!g_boot_validation.begin()) {
    Serial.println(F("[update] running image does not require boot validation"));
  }

#if defined(HYDRO_DIAG_WIFI_IMPACT)
  // Опыт стартует вместе с первым окном «с Wi-Fi»; база счётчиков берётся
  // здесь, чтобы первая дельта не включала чтения инициализации датчика.
  g_wifi_impact.begin(millis());
  g_impact_reads = g_temperature_sensor.directReads();
  g_impact_hits = g_temperature_sensor.directHits();
#endif
}

void loop() {
  handlePinProvisioning();
  const uint32_t now_ms = millis();

  g_wifi.update(now_ms);
  g_link.update(now_ms, g_wifi.isConnected());
  logWifiTransition();

#if defined(HYDRO_DIAG_WIFI_IMPACT)
  runWifiImpactProbe(now_ms);
#endif

  g_ntp.update(now_ms);
  updateTime(now_ms);
  // Отметка времени для записей журнала: те же часы, что и у расписаний. Пока
  // время недостоверно, журнал честно пишет «---- -- -- --:--:--».
  g_log.setClock(g_time.isReliable(), g_time.localTime());
  logTimeSync();
  logTimeReliability();
  rescueTime(now_ms);

  // Заявка на настройки применяется здесь, в цикле управления: она меняет
  // поплавки, часы, автоматику и реле, поэтому из задачи веба это недопустимо.
  handleSettingsRequest();
  handleWifiSettingsRequest();
  handleMqttSettingsRequest();

  g_sensors.update(now_ms);
  g_aht10_sensor.update(now_ms);
  g_water_quality_sensor.update(
      now_ms, g_sensors.temperatureC10(),
      g_sensors.snapshot().temperature_status == hydro::sensors::TempStatus::kOk);
  handleWaterQualityRequest();
  logSensors();

  // Правила безопасности пересчитываются каждый проход: поплавки — обычные
  // входы, чтение занимает микросекунды. Нагрузки получают уже ограниченный
  // набор, поэтому запрет невозможно обойти в другом месте кода.
  g_safety.update(buildSafetyInput());
  logSafety();

  // Сервисный режим: команды оператора исполняются здесь же, чтобы включение
  // канала шло через ту же точку ограничений, что и автоматика.
  g_service.update(now_ms);
  if (g_service.justExpired()) {
    g_log.log(now_ms, hydro::log::EventCode::kServiceExpired);
    Serial.println(F("[service] session expired, control back to automation"));
  }
  handleServiceCommands(now_ms);

  const hydro::safety::SafetyVerdict& verdict = g_safety.verdict();
  // Пока защита требует безопасного состояния, удержание продлевается: после
  // возврата связи нагрузки не включаются в ту же секунду, а ждут kHoldOffMs.
  if (verdict.loads_safe_required) {
    g_automation.holdOff(now_ms);
  }
  g_automation.update(now_ms, g_time.localTime(), g_time.isReliable(), g_sensors.temperatureC10(),
                      g_sensors.snapshot().temperature_status == hydro::sensors::TempStatus::kOk,
                      verdict.pump_allowed);
  logAutomation();

  // Источник требуемого состояния: сервисный режим или автоматика. Ограничения
  // накладывает одна и та же clampDemand(), поэтому сервис не обходит защиту.
  const hydro::relays::LoadDemand requested =
      g_service.active() ? g_service.demand(g_settings.current().pump_pwm_level)
                         : g_automation.demand();
  const hydro::relays::LoadDemand applied_demand = hydro::safety::clampDemand(requested, verdict);
  const bool relay_apply_ok = g_relays.apply(applied_demand);
  if (!relay_apply_ok) {
    const uint8_t failure_mask = g_relays.lastFailureMask();
    if (!g_last_relay_apply_failed || failure_mask != g_last_relay_failure_mask) {
      g_log.log(now_ms, hydro::log::EventCode::kRelayApplyFailed,
                static_cast<int16_t>(failure_mask));
    }
    g_last_relay_apply_failed = true;
    g_last_relay_failure_mask = failure_mask;
  } else if (g_last_relay_apply_failed) {
    g_log.log(now_ms, hydro::log::EventCode::kRelayApplyRecovered);
    g_last_relay_apply_failed = false;
    g_last_relay_failure_mask = 0;
  }

  const uint16_t applied_pump_pwm = g_relays.applied().pump_pwm;
  if (applied_pump_pwm != g_last_pump_applied) {
    g_last_pump_applied = applied_pump_pwm;
    g_log.log(now_ms, hydro::log::EventCode::kPumpApplied, static_cast<int16_t>(applied_pump_pwm));
  }

  if (static_cast<uint32_t>(now_ms - g_last_relay_verify_ms) >= kRelayVerifyIntervalMs) {
    g_last_relay_verify_ms = now_ms;
    g_log.log(now_ms, hydro::log::EventCode::kRelayVerify, static_cast<int16_t>(g_relays.verify()));
  }

  updateStatusLed(now_ms);
  // Update commands are executed only after the current relay state has been
  // applied, so UpdateSafetyAdapter observes the real safe/off state.
  handleUpdateCommand();
  updateJournalFile(now_ms);

  // OTA и Telnet поднимаются только после первого успешного подключения:
  // mDNS и сокеты бессмысленны без сети.
  if (g_wifi.isConnected() && !g_ota.isStarted()) {
    g_ota.begin(hydro::secrets::kHostname, hydro::secrets::kOtaPassword);
  }
  g_ota.update();

  if (g_wifi.isConnected() && !g_telnet_log.isStarted()) {
    g_telnet_log.begin();
  }
  g_telnet_log.update();

  if (g_wifi.webAvailable() && !g_web.isStarted()) {
    g_web_task_started = g_web.begin();
    if (g_web_task_started) {
      g_log.log(millis(), hydro::log::EventCode::kWebStarted,
                static_cast<int16_t>(hydro::web::kHttpPort));
      Serial.printf(F("[web] http://%s/\n"), g_wifi.ipAddress());
    } else {
      g_log.log(millis(), hydro::log::EventCode::kWebStartFailed);
      Serial.println(F("[web] task creation failed, HTTP is not served"));
    }
  }

  updateBootValidation(g_wifi.isConnected());

  // Снимок публикуется на каждом проходе: веб-страница показывает состояние не
  // старше одного прохода, а копия структуры из простых типов стоит дешевле
  // любых согласований между задачами.
  g_status.publish(buildStatusSnapshot(now_ms));

  // Подтверждения уходят вебу только после публикации снимка: браузер, получив
  // «выполнено», обязан увидеть новое состояние.
  publishSettingsResult();
  publishWaterQualityResult();
  publishWifiResult();
  publishMqttResult();
  publishServiceResults();

  if (g_update_restart_pending) {
    g_update_restart_pending = false;
    g_file_sink.flushNow();
    Serial.println(F("[update] commit accepted, rebooting into new OTA slot"));
    delay(100);
    ESP.restart();
  }

  delay(kLoopPeriodMs);
}