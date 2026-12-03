#pragma once

#include <Arduino.h>
#include <WebServer.h>
#include <atomic>
#include <cstddef>
#include <cstdint>

#include "hydro/io/journal_storage.hpp"
#include "hydro/update/update_mailbox.hpp"
#include "hydro/web/diagnostics_page.hpp"
#include "hydro/web/log_page.hpp"
#include "hydro/web/monitor_page.hpp"
#include "hydro/web/mqtt_form.hpp"
#include "hydro/web/mqtt_mailbox.hpp"
#include "hydro/web/mqtt_page.hpp"
#include "hydro/web/service_form.hpp"
#include "hydro/web/service_mailbox.hpp"
#include "hydro/web/service_page.hpp"
#include "hydro/web/settings_form.hpp"
#include "hydro/web/settings_mailbox.hpp"
#include "hydro/web/settings_page.hpp"
#include "hydro/web/status_json.hpp"
#include "hydro/web/status_store.hpp"
#include "hydro/web/water_quality_form.hpp"
#include "hydro/web/water_quality_mailbox.hpp"
#include "hydro/web/wifi_form.hpp"
#include "hydro/web/wifi_mailbox.hpp"
#include "hydro/web/wifi_page.hpp"

#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

namespace hydro {
namespace web {

/// @brief Порт HTTP-сервера.
constexpr uint16_t kHttpPort = 80;

/// @brief Размер стека задачи веб-сервера, байт (AGENTS.md §10.3).
constexpr uint32_t kWebTaskStackBytes = 8192;

/// @brief Приоритет задачи веб-сервера (AGENTS.md §10.3).
constexpr UBaseType_t kWebTaskPriority = 1;

/// @brief Ядро задачи веб-сервера: логика управления остаётся на ядре 1.
constexpr BaseType_t kWebTaskCore = 0;

/// @brief Период обработки запросов, мс.
///
/// @details Браузер открывает несколько соединений сразу (страница, JSON,
/// иконка), поэтому пауза короткая: сервер держит один listen-сокет и
/// обслуживает клиентов по одному.
constexpr uint32_t kWebTaskPeriodMs = 2;

/// @brief Сколько раз за проход пробовать обработать клиента.
///
/// @details Одно соединение не должно задерживать остальные: за проход
/// обслуживается пачка, затем задача отдаёт процессор.
constexpr uint8_t kWebPassesPerTick = 4;

/// @brief Сколько запросов логировать в Serial после запуска.
///
/// @details Диагностика подключения: видно, доходят ли запросы с телефона и с
/// какого адреса. Первые запросы логируются все, дальше — только с новых
/// адресов, чтобы Serial не превращался в поток.
constexpr uint8_t kRequestLogLimit = 100;

/// @brief Сколько разных адресов запоминается для логирования.
constexpr uint8_t kRequestLogIps = 4;

/// @brief Сколько задача веба ждёт подтверждения заявки на настройки, мс.
///
/// @details Цикл управления просыпается каждые 10 мс и забирает заявку сразу,
/// поэтому ожидание короткое. Если ответа нет, браузер получает 503 и повторяет
/// попытку — лучше честный отказ, чем «сохранено» без подтверждения.
constexpr uint32_t kResultTimeoutMs = 1000;

/// @brief Ёмкость буфера ответа: хватает и страницам, и JSON.
constexpr size_t kResponseBufferSize = (kDiagnosticsPageCapacity > kStatusJsonCapacity)
                                           ? kDiagnosticsPageCapacity
                                           : kStatusJsonCapacity;

/// @brief HTTP-сервер в отдельной задаче FreeRTOS (план §P9, AGENTS.md §10.3).
///
/// @details Задача читает только снимок состояния из `StatusStore` и не
/// обращается ни к I²C, ни к настройкам, ни к журналу: сеть — клиент состояния,
/// а не владелец (AGENTS.md §1). Логика управления остаётся в `loop()`.
///
/// Ответы собираются в статическом буфере: `String` и динамическая память в
/// обработчике не используются. Если ответ не поместился, отдаётся ошибка 500,
/// а счётчик `truncationCount()` увеличивается — обрезанный JSON или HTML
/// отдавать нельзя.
class WebServer {
public:
  /// @brief Создать сервер.
  /// @param store Хранилище снимков состояния; должен жить дольше сервера.
  /// @param mailbox Почтовый ящик заявок на настройки; должен жить дольше сервера.
  /// @param service_box Очередь сервисных команд; должна жить дольше сервера.
  /// @param journal Чтение файла журнала; nullptr — файл недоступен.
  WebServer(StatusStore& store, SettingsMailbox& mailbox, WifiSettingsMailbox& wifi_box,
            ServiceMailbox& service_box, MqttMailbox& mqtt_box, update::UpdateMailbox& update_box,
            WaterQualityMailbox& water_quality_box, io::JournalReader* journal) noexcept;

  /// @brief Зарегистрировать маршруты, поднять сервер и создать задачу.
  /// @return `false`, если задачу создать не удалось.
  ///
  /// @details Повторный вызов после успешного запуска ничего не делает.
  /// Вызывается из `loop()` после первого подключения к сети: без сети сокет
  /// бесполезен.
  bool begin() noexcept;

  /// @brief Сервер запущен.
  [[nodiscard]] bool isStarted() const noexcept { return _started; }

  /// @brief Сколько HTTP-запросов обслужено.
  [[nodiscard]] uint32_t requestCount() const noexcept {
    return _requests.load(std::memory_order_relaxed);
  }

  /// @brief Сколько ответов не поместилось в буфер.
  [[nodiscard]] uint32_t truncationCount() const noexcept {
    return _truncations.load(std::memory_order_relaxed);
  }

  /// @brief Адрес последнего клиента, от которого пришёл запрос.
  ///
  /// @details Диагностика подключения: если с телефона страница не открывается,
  /// достаточно посмотреть `/api/status` с компьютера — виден ли адрес телефона.
  /// Если нет, запросы не доходят до платы, и причина в сети, а не в прошивке.
  [[nodiscard]] const char* lastClientIp() const noexcept { return _last_client; }

private:
  static void taskEntry(void* argument) noexcept;
  void run() noexcept;
  void handleMonitor() noexcept;
  void handleDiagnostics() noexcept;
  void handleStatus() noexcept;
  void handleNotFound() noexcept;
  void handleSettingsPage() noexcept;
  void handleSettingsSave() noexcept;
  void handleWifiPage() noexcept;
  void handleWifiSave() noexcept;
  void handleWifiSetup() noexcept;
  void handleMqttPage() noexcept;
  void handleMqttSave() noexcept;
  void handleWaterQualityCalibration() noexcept;
  void handleServicePage() noexcept;
  void handleServiceSave() noexcept;
  void handleLogPage() noexcept;
  void handleLogText() noexcept;
  void handleLogBinary() noexcept;
  void handleFavicon() noexcept;
  void handleUpdateInfo() noexcept;
  void handleUpdateSession() noexcept;
  void handleUpdateImageRequest() noexcept;
  void handleUpdateStatus() noexcept;
  void handleUpdateCommit() noexcept;
  void handleUpdateCancel() noexcept;
  void handleUpdateImage() noexcept;

  /// @brief Отправить полностью сформированный буфер с явной длиной.
  ///
  /// @details Заголовки и тело пишутся напрямую в текущий `WiFiClient`, без
  /// `WebServer::send()` и его промежуточной строки. Это важно для больших
  /// ответов: клиент получает ровно сформированные байты, а не только заголовки
  /// или обрезанное тело.
  /// @param extra_headers Дополнительные уже сформированные заголовки либо nullptr.
  void sendBuffer(int code, const char* content_type, const char* data, size_t length,
                  const char* extra_headers = nullptr) noexcept;

  /// @brief Записать запрос в Serial для диагностики подключения.
  /// @param method Метод запроса.
  /// @param uri Путь запроса.
  void noteRequest(const char* method, const char* uri) noexcept;
  bool waitForResult(uint32_t sequence, SettingsResult& result) noexcept;
  bool waitForServiceResult(uint32_t sequence, ServiceResult& result) noexcept;
  bool waitForMqttResult(uint32_t sequence, MqttResult& result) noexcept;
  bool waitForWifiResult(uint32_t sequence, WifiResult& result) noexcept;
  bool waitForWaterQualityResult(uint32_t sequence, WaterQualityCalibrationResult& result) noexcept;
  bool waitForUpdateResult(uint32_t sequence, update::UpdateResult& result) noexcept;
  bool submitUpdateCommand(update::UpdateCommand& command, update::UpdateResult& result) noexcept;
  void abortUpdateUpload() noexcept;
  bool copyBodyField(const char* body, const char* key, char* out, size_t capacity) noexcept;
  void sendUpdateResult(int code, const update::UpdateResult& result) noexcept;
  void sendSettingsPage(int code, const char* notice, bool notice_ok) noexcept;
  void sendWifiPage(int code, const char* notice, bool notice_ok) noexcept;
  void sendDiagnosticsPage() noexcept;
  void sendMqttPage(int code, const char* notice, bool notice_ok) noexcept;
  void sendServicePage(int code, const char* notice, bool notice_ok) noexcept;

  ::WebServer _http;
  StatusStore& _store;
  SettingsMailbox& _mailbox;
  WifiSettingsMailbox& _wifi_box;
  ServiceMailbox& _service_box;
  MqttMailbox& _mqtt_box;
  update::UpdateMailbox& _update_box;
  WaterQualityMailbox& _water_quality_box;
  io::JournalReader* _journal;
  char _buffer[kResponseBufferSize];
  std::atomic<bool> _started{false};
  std::atomic<uint32_t> _requests{0};
  std::atomic<uint32_t> _truncations{0};
  char _last_client[kIpTextLength] = {};
  uint32_t _update_upload_sequence = 0;
  bool _update_upload_failed = false;
  char _update_upload_session[update::kSessionTokenLength] = {};
  update::UpdateCommand _update_command{};
  update::UpdateResult _update_upload_result{};
};

}  // namespace web
}  // namespace hydro
