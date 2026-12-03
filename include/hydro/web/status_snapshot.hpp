#pragma once

#include <cstdint>

#include "hydro/mqtt/mqtt_settings.hpp"
#include "hydro/net/wifi_manager.hpp"
#include "hydro/pump/pump_cycle.hpp"
#include "hydro/sensors/climate.hpp"
#include "hydro/sensors/line_probe.hpp"
#include "hydro/sensors/temperature.hpp"
#include "hydro/sensors/water_quality.hpp"
#include "hydro/service/service_mode.hpp"
#include "hydro/settings/settings.hpp"
#include "hydro/time/time_manager.hpp"

namespace hydro {
namespace web {

/// @brief Длина строки версии прошивки с завершающим нулём.
constexpr uint8_t kFirmwareTextLength = 12;

/// @brief Длина строки IP-адреса с завершающим нулём.
constexpr uint8_t kIpTextLength = 16;

/// @brief Длина строки SSID с завершающим нулём (по стандарту — 32 знака).
constexpr uint8_t kSsidTextLength = 33;

/// @brief Снимок сервисного режима для страницы `/service`.
///
/// @details Разрешения и причины отказа считает цикл управления через
/// `service::checkChannel()` — ту же функцию, которой пользуется исполнитель
/// команд. Поэтому страница показывает ровно то, что произойдёт при нажатии.
struct ServiceSnapshot {
  bool active;                                          ///< Сеанс сервисного режима активен.
  uint32_t remaining_ms;                                ///< Остаток сеанса, мс.
  bool channel_on[service::kServiceChannelCount];       ///< Канал включён оператором.
  bool channel_allowed[service::kServiceChannelCount];  ///< Канал разрешён к включению.
  service::DenyReason channel_reason[service::kServiceChannelCount];  ///< Причина отказа.
  uint8_t pending_commands;      ///< Команд в очереди на исполнение.
  uint32_t commands_total;       ///< Команд принято с момента запуска.
  uint32_t refused_total;        ///< Команд отклонено защитой.
  bool manual_watering_allowed;  ///< Разовый полив разрешён всеми условиями автополива.
  service::DenyReason manual_watering_reason;  ///< Причина блокировки разового полива.
};

/// @brief Снимок MQTT без секретного пароля.
struct MqttSnapshot {
  mqtt::ConnectionState state;
  bool enabled;
  bool has_password;
  uint16_t port;
  uint32_t reconnects;
  uint32_t publish_failures;
  uint32_t last_publish_ms;
  int32_t last_connect_error;
  int32_t last_tls_error;
  char host[mqtt::kHostLength];
  char username[mqtt::kUsernameLength];
  char device_id[mqtt::kDeviceIdLength];
  char root_topic[mqtt::kRootTopicLength];
};

/// @brief Снимок состояния установки для веб-интерфейса.
///
/// @details Только простые типы: структуру можно скопировать целиком под
/// критической секцией и отдать в другую задачу (AGENTS.md §10.4). Строки —
/// фиксированные массивы, динамической памяти нет.
///
/// Снимок описывает то, что уже произошло: применённое состояние нагрузок,
/// решение правил защиты, показания датчиков. Веб не выводит состояние из
/// команд и не обращается к железу сам.
struct StatusSnapshot {
  // Идентификация и память.
  char firmware[kFirmwareTextLength];     ///< Firmware version (legacy alias).
  char web_version[kFirmwareTextLength];  ///< Embedded web interface version.
  uint32_t uptime_ms;                     ///< Uptime since boot, milliseconds.
  uint32_t heap_free;                     ///< Free heap, bytes.
  uint32_t heap_min_free;                 ///< Minimum free heap, bytes.
  uint8_t reset_reason;                   ///< Reset reason (esp_reset_reason code).

  // Время.
  bool time_reliable;                ///< Время достоверно; без него автополив запрещён.
  time::TimeStatus time_status;      ///< Исход последнего обращения к источнику.
  uint16_t year;                     ///< Год местного времени.
  uint8_t month;                     ///< Месяц местного времени, 1…12.
  uint8_t day;                       ///< День местного времени, 1…31.
  uint8_t hour;                      ///< Часы местного времени, 0…23.
  uint8_t minute;                    ///< Минуты местного времени, 0…59.
  uint8_t second;                    ///< Секунды местного времени, 0…59.
  int16_t utc_offset_minutes;        ///< Смещение местного времени от UTC, минуты.
  bool time_suspect;                 ///< RTC не подтверждён, действует резерв времени.
  bool time_network_fallback;        ///< Расписания поддерживаются актуальным NTP.
  uint32_t time_grace_remaining_ms;  ///< Остаток текущего окна до остановки, мс.

  // Время источника (RTC) и последняя сетевая сверка: для диагностики расхождения.
  bool has_rtc_time;                   ///< RTC хоть раз ответил.
  bool rtc_time_valid;                 ///< Значение RTC в допустимом диапазоне.
  uint16_t rtc_year;                   ///< Год по RTC (местное время).
  uint8_t rtc_month;                   ///< Месяц по RTC.
  uint8_t rtc_day;                     ///< День по RTC.
  uint8_t rtc_hour;                    ///< Часы по RTC.
  uint8_t rtc_minute;                  ///< Минуты по RTC.
  uint8_t rtc_second;                  ///< Секунды по RTC.
  bool has_network_time;               ///< Эталонное (сетевое) время применялось.
  uint16_t net_year;                   ///< Год последней сверки (местное время).
  uint8_t net_month;                   ///< Месяц последней сверки.
  uint8_t net_day;                     ///< День последней сверки.
  uint8_t net_hour;                    ///< Часы последней сверки.
  uint8_t net_minute;                  ///< Минуты последней сверки.
  uint8_t net_second;                  ///< Секунды последней сверки.
  int32_t time_delta_seconds;          ///< Network minus RTC at last reference, s.
  int32_t time_current_delta_seconds;  ///< RTC minus expected current time, s.
  uint32_t time_syncs;                 ///< Number of applied references.
  uint32_t rtc_write_failures;         ///< Сколько раз запись времени в RTC не удалась.

  // Датчики.
  sensors::TempStatus temperature_status;  ///< Исход последнего измерения.
  int16_t temperature_c10;                 ///< Температура жидкости, десятые доли °C.
  bool temperature_suspect;  ///< Идёт окно температуры: последнее измерение не удалось.
  uint32_t temperature_grace_remaining_ms;      ///< Остаток окна температуры; 0 — окна нет.
  uint32_t temperature_updates;                 ///< Сколько достоверных измерений получено.
  sensors::TemperatureBus temperature_bus;      ///< Состояние шины 1-Wire по последнему поиску.
  uint8_t temperature_devices;                  ///< Сколько датчиков найдено на шине.
  sensors::LineState temperature_line_state;    ///< Подтверждена ли внешняя подтяжка линии.
  uint8_t temperature_pin;                      ///< Пин, который опрашивает прошивка.
  uint32_t temperature_reset_tries;             ///< Сколько раз сбрасывали шину.
  uint32_t temperature_reset_hits;              ///< Сколько сбросов дали импульс присутствия.
  uint32_t temperature_search_fails;            ///< Поиски с импульсом, но без устройства.
  uint8_t temperature_recovery_attempts;        ///< Попыток снять залипание линии.
  uint8_t temperature_recovery_successes;       ///< Из них удачных.
  sensors::LineWiring temperature_line_wiring;  ///< Чем линия 1-Wire держится снаружи.
  uint32_t temperature_direct_reads;            ///< Прямых чтений без ROM-поиска.
  uint32_t temperature_direct_hits;             ///< Из них с верным CRC.
  uint8_t temperature_scratchpad[9];            ///< Последние прочитанные байты скрэтпада.
  bool temperature_parasite;                    ///< Датчик питается от линии данных.
  // AHT10 на I²C 0x38: необязательный датчик климата.
  sensors::ClimateStatus climate_status;        ///< Исход последнего чтения AHT10.
  int16_t climate_temperature_c10;              ///< Температура воздуха, десятые доли °C.
  uint16_t climate_humidity_centi_percent;      ///< Влажность, сотые доли процента.
  bool climate_suspect;                         ///< Идёт окно удержания значения.
  uint32_t climate_grace_remaining_ms;          ///< Остаток окна удержания.
  uint32_t climate_reads;                       ///< Число попыток чтения.
  uint32_t climate_updates;                     ///< Число достоверных чтений.
  uint32_t climate_failures;                    ///< Число неудачных чтений.
  bool climate_present;                         ///< AHT10 ответил на адресе 0x38.
  uint8_t i2c_mask;                             ///< Маска ответивших устройств I²C.
  bool i2c_critical;                            ///< Потерян критичный модуль нагрузок.
  uint32_t i2c_polls;                           ///< Сколько раз опрошена шина I²C.
  sensors::WaterQualitySnapshot water_quality;  ///< pH и TDS/EC.

  // Нагрузки: состояние, записанное в модули.
  bool load_light;         ///< Освещение включено.
  bool load_heater;        ///< Нагреватель включён.
  bool load_fans;          ///< Вентиляторы включены.
  bool load_compressor;    ///< Компрессор работает (логическое состояние нагрузки).
  uint16_t load_pump_pwm;  ///< Уровень ШИМ насоса, 0…4095.

  // Автоматика.
  uint8_t stage;                 ///< Номер стадии выращивания, 1…3 во внешнем снимке.
  uint16_t stage_day;            ///< День выращивания с 1; 0 — неизвестен.
  bool calendar_used;            ///< Стадия взята из календаря, а не задана вручную.
  bool water_window_open;        ///< Окно автополива открыто.
  bool night;                    ///< Сейчас ночь по настройкам.
  pump::PumpPhase pump_phase;    ///< Фаза цикла полива.
  bool pump_held;                ///< Цикл заморожен удержанием: таймер фазы стоит.
  bool pump_manual;              ///< Рабочая фаза запущена вручную из веба.
  uint32_t pump_starts_total;    ///< Пусков насоса всего.
  uint32_t pump_starts_window;   ///< Пусков насоса в текущем окне.
  uint32_t pump_starts_today;    ///< Пусков насоса за текущие сутки (сброс в 00:00).
  uint32_t pump_remaining_ms;    ///< Остаток текущей фазы, мс.
  uint32_t pump_elapsed_ms;      ///< Сколько текущая фаза уже длится, мс.
  uint32_t pump_phase_total_ms;  ///< Полная длительность текущей фазы, мс.
  uint16_t pump_run_seconds;     ///< Настроенная работа насоса, с.
  uint16_t pump_pause_minutes;   ///< Настроенная пауза насоса, мин.
  uint32_t pump_last_pause_ms;   ///< Сколько длилась последняя завершённая пауза, мс.
  uint32_t pump_last_run_ms;     ///< Сколько длился последний рабочий интервал, мс.

  // Нагрев и вентиляторы: состояние и таймеры (монитор и диагностика).
  uint32_t heater_pause_remaining_ms;  ///< Остаток минимальной паузы, мс.
  uint32_t heater_on_elapsed_ms;       ///< Сколько длится текущее включение, мс.
  uint32_t heater_on_total_ms;         ///< Суммарное время работы с запуска, мс.
  uint32_t heater_on_count;            ///< Сколько раз нагреватель включался.
  uint16_t heater_min_pause_s;         ///< Настроенная минимальная пауза, с.
  uint32_t fan_phase_remaining_ms;     ///< Остаток текущей фазы вентиляторов, мс.
  uint32_t fan_phase_elapsed_ms;       ///< Сколько фаза уже длится, мс.
  uint32_t fan_phase_total_ms;         ///< Полная длительность фазы, мс.
  uint16_t fan_on_seconds;             ///< Действующий рабочий интервал, с.
  uint16_t fan_off_seconds;            ///< Действующий интервал паузы, с.
  settings::FanMode fan_mode;          ///< Режим вентиляторов.
  uint32_t hold_remaining_ms;          ///< Остаток удержания нагрузок, мс; 0 — штатная работа.

  // Защита.
  bool alarm_low_level;  ///< Авария низкого уровня защёлкнута.
  bool overflow;         ///< Перелив сейчас (только информация).
  // Сырые уровни поплавков: диагностика «вода есть, а сработало» — ошибка
  // полярности или замыкание. Показываются на мониторе рядом с трактовкой.
  bool float_min_raw_high;     ///< Электрический уровень на GPIO32 (true — высокий).
  bool float_max_raw_high;     ///< Электрический уровень на GPIO33 (true — высокий).
  bool float_min_triggered;    ///< Поплавок минимума считается сработавшим.
  bool float_max_triggered;    ///< Поплавок максимума считается сработавшим.
  bool float_min_active_high;  ///< Действующая полярность минимума (true — активный HIGH).
  bool float_max_active_high;  ///< Действующая полярность максимума (true — активный HIGH).
  // Чем держатся входы поплавков снаружи, без внутренней подтяжки платы. Показывает
  // положение переключателя модуля: PULL_DOWN маскируется внутренней подтяжкой.
  sensors::LineWiring float_min_wiring;
  sensors::LineWiring float_max_wiring;
  bool pump_allowed;         ///< Насос разрешён правилами защиты.
  bool heater_allowed;       ///< Нагреватель разрешён правилами защиты.
  bool watering_allowed;     ///< Автополив разрешён.
  bool loads_safe_required;  ///< Нагрузки должны быть в безопасном состоянии.

  // Сеть.
  bool wifi_connected;               ///< Соединение установлено.
  net::WifiState wifi_state;         ///< Состояние автомата подключения.
  uint32_t wifi_attempt;             ///< Номер текущей попытки подключения.
  int16_t wifi_rssi;                 ///< Уровень сигнала, дБм; 0 — связи нет.
  char ip[kIpTextLength];            ///< IP-адрес платы либо «0.0.0.0».
  char ssid[kSsidTextLength];        ///< SSID активного профиля.
  uint32_t link_connects;            ///< Сколько раз связь устанавливалась.
  uint32_t link_disconnects;         ///< Сколько раз связь терялась.
  uint32_t link_last_outage_ms;      ///< Длительность последней потери связи, мс.
  uint32_t link_longest_outage_ms;   ///< Наибольшая потеря связи, мс.
  bool wifi_provisioning;            ///< Включён SoftAP первичной настройки.
  bool wifi_ap_password_is_default;  ///< Остался заводской пароль SoftAP.
  uint8_t wifi_profile_count;        ///< Число сохранённых профилей.
  char wifi_ap_ssid[kSsidTextLength];
  char wifi_profile_ssids[net::kWifiMaxProfiles][kSsidTextLength];

  // Журнал.
  uint32_t log_accepted;    ///< Сколько записей принято.
  uint32_t log_dropped;     ///< Сколько записей вытеснено переполнением.
  uint32_t log_suppressed;  ///< Сколько повторов подавлено.

  // Файловый журнал.
  uint32_t log_file_bytes;      ///< Размер файла журнала, байт.
  uint32_t log_file_dropped;    ///< Записей не удалось записать в файл.
  uint32_t log_file_rotations;  ///< Сколько раз файл журнала сменялся.
  uint32_t fs_free_bytes;       ///< Свободно в файловой системе, байт.

  // Веб.
  uint32_t web_requests;                ///< Сколько HTTP-запросов обслужено.
  uint32_t web_truncated;               ///< Сколько ответов не поместилось в буфер.
  char web_last_client[kIpTextLength];  ///< Адрес последнего клиента.

  // Индикация.
  bool led_on;  ///< Светодиод горит на момент снимка (диагностика индикации).

  // Настройки: делятся на группы, форма отправляется как text/plain.
  settings::Settings settings;  ///< Набор, действующий на момент снимка.

  // Сервисный режим: сеанс, состояние каналов и причины отказа.
  ServiceSnapshot service;  ///< Состояние сервисного режима.
  MqttSnapshot mqtt;        ///< Состояние MQTT без пароля.
};

}  // namespace web
}  // namespace hydro
