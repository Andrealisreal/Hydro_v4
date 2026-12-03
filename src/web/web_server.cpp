#include "hydro/web/web_server.hpp"

#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "hydro/web/detail/pgm_compat.hpp"
#include "hydro/web/detail/text_buffer.hpp"

namespace hydro {
namespace web {
namespace {

/// @brief Ответ на неизвестный путь (план §P9: 404 на неизвестный путь).
const char kNotFoundPage[] HYDRO_PROGMEM =
    "<!DOCTYPE html>\n<html lang=\"ru\">\n<head>\n<meta charset=\"utf-8\">\n"
    "<title>Страница не найдена</title>\n"
    "<style>body{font:16px/1.5 system-ui,sans-serif;margin:40px;color:#15201a}"
    "a{color:#1f6f43}</style>\n</head>\n<body>\n<h1>404 — страница не найдена</h1>\n"
    "<p><a href=\"/\">Монитор установки</a></p>\n</body>\n</html>\n";

/// @brief Ответ, когда сформированный ответ не поместился в буфер.
const char kTruncatedPage[] HYDRO_PROGMEM =
    "<!DOCTYPE html>\n<html lang=\"ru\">\n<head>\n<meta charset=\"utf-8\">\n"
    "<title>Ответ не сформирован</title>\n</head>\n<body>\n"
    "<h1>Ответ не поместился в буфер контроллера</h1>\n"
    "<p>Это дефект прошивки: сообщите о нём, указав счётчик truncated из /api/status.</p>\n"
    "</body>\n</html>\n";

/// @brief Перевести код HTTP в короткую причину ответа.
const char* statusReason(int code) noexcept {
  switch (code) {
    case 200:
      return "OK";
    case 204:
      return "No Content";
    case 400:
      return "Bad Request";
    case 302:
      return "Found";
    case 404:
      return "Not Found";
    case 409:
      return "Conflict";
    case 500:
      return "Internal Server Error";
    case 503:
      return "Service Unavailable";
    default:
      return "Unknown";
  }
}

}  // namespace

WebServer::WebServer(StatusStore& store, SettingsMailbox& mailbox, WifiSettingsMailbox& wifi_box,
                     ServiceMailbox& service_box, MqttMailbox& mqtt_box,
                     update::UpdateMailbox& update_box, WaterQualityMailbox& water_quality_box,
                     io::JournalReader* journal) noexcept
    : _http(kHttpPort),
      _store(store),
      _mailbox(mailbox),
      _wifi_box(wifi_box),
      _service_box(service_box),
      _mqtt_box(mqtt_box),
      _update_box(update_box),
      _water_quality_box(water_quality_box),
      _journal(journal) {}

bool WebServer::begin() noexcept {
  if (_started.load(std::memory_order_relaxed)) {
    return true;
  }

  // Маршруты регистрируются до старта задачи: обработчики выполняются только
  // в ней, поэтому обращений к WebServer из двух потоков не бывает.
  _http.on("/", HTTP_GET, [this]() { handleMonitor(); });
  _http.on("/diagnostics", HTTP_GET, [this]() { handleDiagnostics(); });
  _http.on("/api/status", HTTP_GET, [this]() { handleStatus(); });
  _http.on("/settings", HTTP_GET, [this]() { handleSettingsPage(); });
  _http.on("/api/settings", HTTP_POST, [this]() { handleSettingsSave(); });
  _http.on("/wifi", HTTP_GET, [this]() { handleWifiPage(); });
  _http.on("/api/wifi", HTTP_POST, [this]() { handleWifiSave(); });
  _http.on("/api/wifi/setup", HTTP_POST, [this]() { handleWifiSetup(); });
  _http.on("/mqtt", HTTP_GET, [this]() { handleMqttPage(); });
  _http.on("/api/mqtt", HTTP_POST, [this]() { handleMqttSave(); });
  _http.on("/api/water-quality/calibration", HTTP_POST,
           [this]() { handleWaterQualityCalibration(); });
  _http.on("/service", HTTP_GET, [this]() { handleServicePage(); });
  _http.on("/api/service", HTTP_POST, [this]() { handleServiceSave(); });
  _http.on("/log", HTTP_GET, [this]() { handleLogPage(); });
  _http.on("/api/log", HTTP_GET, [this]() { handleLogText(); });
  _http.on("/log.bin", HTTP_GET, [this]() { handleLogBinary(); });
  // Браузер телефона всегда запрашивает иконку. Без маршрута на каждый показ
  // страницы уходила бы целая страница 404 — лишняя нагрузка на единственный
  // сокет сервера.
  _http.on("/favicon.ico", HTTP_GET, [this]() { handleFavicon(); });
  _http.on("/api/update/info", HTTP_GET, [this]() { handleUpdateInfo(); });
  _http.on("/api/update/session", HTTP_POST, [this]() { handleUpdateSession(); });
  _http.on("/api/update/status", HTTP_GET, [this]() { handleUpdateStatus(); });
  _http.on("/api/update/commit", HTTP_POST, [this]() { handleUpdateCommit(); });
  _http.on("/api/update/cancel", HTTP_POST, [this]() { handleUpdateCancel(); });
  _http.on(
      "/api/update/image", HTTP_POST, [this]() { handleUpdateImageRequest(); },
      [this]() { handleUpdateImage(); });
  // Legacy PUT remains registered while controllers without the upload-method
  // capability are upgraded. New firmware advertises POST in /api/update/info.
  _http.on(
      "/api/update/image", HTTP_PUT, [this]() { handleUpdateImageRequest(); },
      [this]() { handleUpdateImage(); });
  _http.onNotFound([this]() { handleNotFound(); });
  _http.begin();

  const BaseType_t created =
      xTaskCreatePinnedToCore(&WebServer::taskEntry, "hydro-web", kWebTaskStackBytes, this,
                              kWebTaskPriority, nullptr, kWebTaskCore);
  // Сокет уже открыт, поэтому попытка считается сделанной: повторный begin()
  // заново регистрировал бы маршруты и открывал второй сокет.
  _started.store(true, std::memory_order_relaxed);
  return created == pdPASS;
}

void WebServer::taskEntry(void* argument) noexcept {
  static_cast<WebServer*>(argument)->run();
}

void WebServer::run() noexcept {
  for (;;) {
    // handleClient() разбирает один запрос и не держит задачу дольше времени
    // ожидания данных. Пачка вызовов обслуживает несколько соединений сразу:
    // браузер открывает страницу, JSON и иконку почти одновременно.
    for (uint8_t pass = 0; pass < kWebPassesPerTick; ++pass) {
      _http.handleClient();
    }
    // Пауза отдаёт процессор остальным задачам ядра 0.
    vTaskDelay(pdMS_TO_TICKS(kWebTaskPeriodMs));
  }
}

void WebServer::sendBuffer(int code, const char* content_type, const char* data, size_t length,
                           const char* extra_headers) noexcept {
  const char* additional = extra_headers != nullptr ? extra_headers : "";
  char header[256];
  const int header_length = std::snprintf(
      header, sizeof(header),
      "HTTP/1.1 %d %s\r\nContent-Type: %s\r\nContent-Length: %lu\r\n"
      "Connection: close\r\nCache-Control: no-store\r\n%s\r\n",
      code, statusReason(code), content_type, static_cast<unsigned long>(length), additional);
  if (header_length <= 0 || static_cast<size_t>(header_length) >= sizeof(header)) {
    return;
  }

  // WebServer::sendHeader() stores headers for WebServer::send(), so it cannot
  // be mixed with this direct response path. Per-route headers are included in
  // this single fixed buffer instead.
  auto& client = _http.client();
  client.write(reinterpret_cast<const uint8_t*>(header), static_cast<size_t>(header_length));
  if (data != nullptr && length > 0) {
    client.write(reinterpret_cast<const uint8_t*>(data), length);
  }
  // `Connection: close` is a protocol promise; explicitly release the socket
  // so the single-listener WebServer can accept the next browser request.
  client.stop();
}

void WebServer::handleMonitor() noexcept {
  noteRequest("GET", "/");
  _requests.fetch_add(1, std::memory_order_relaxed);
  const StatusSnapshot snapshot = _store.copy();
  if (snapshot.wifi_provisioning) {
    static const char kProvisioningRedirect[] = "Настройка сети: /wifi\n";
    sendBuffer(302, "text/plain; charset=utf-8", kProvisioningRedirect,
               sizeof(kProvisioningRedirect) - 1U, "Location: /wifi\r\n");
    return;
  }
  size_t length = 0;
  if (!formatMonitorPage(snapshot, _buffer, sizeof(_buffer), length)) {
    _truncations.fetch_add(1, std::memory_order_relaxed);
    sendBuffer(500, "text/html; charset=utf-8", kTruncatedPage, sizeof(kTruncatedPage) - 1);
    return;
  }
  sendBuffer(200, "text/html; charset=utf-8", _buffer, length);
}

void WebServer::handleDiagnostics() noexcept {
  noteRequest("GET", "/diagnostics");
  _requests.fetch_add(1, std::memory_order_relaxed);
  sendDiagnosticsPage();
}

void WebServer::sendDiagnosticsPage() noexcept {
  const StatusSnapshot snapshot = _store.copy();
  size_t length = 0;
  if (!formatDiagnosticsPage(snapshot, _buffer, sizeof(_buffer), length)) {
    _truncations.fetch_add(1, std::memory_order_relaxed);
    sendBuffer(500, "text/html; charset=utf-8", kTruncatedPage, sizeof(kTruncatedPage) - 1);
    return;
  }
  sendBuffer(200, "text/html; charset=utf-8", _buffer, length);
}

void WebServer::handleStatus() noexcept {
  noteRequest("GET", "/api/status");
  _requests.fetch_add(1, std::memory_order_relaxed);
  const StatusSnapshot snapshot = _store.copy();
  size_t length = 0;
  if (!formatStatusJson(snapshot, _buffer, sizeof(_buffer), length)) {
    _truncations.fetch_add(1, std::memory_order_relaxed);
    sendBuffer(500, "text/html; charset=utf-8", kTruncatedPage, sizeof(kTruncatedPage) - 1);
    return;
  }
  sendBuffer(200, "application/json; charset=utf-8", _buffer, length);
}

void WebServer::sendSettingsPage(int code, const char* notice, bool notice_ok) noexcept {
  const StatusSnapshot snapshot = _store.copy();
  size_t length = 0;
  if (!formatSettingsPage(snapshot, notice, notice_ok, _buffer, sizeof(_buffer), length)) {
    _truncations.fetch_add(1, std::memory_order_relaxed);
    sendBuffer(500, "text/html; charset=utf-8", kTruncatedPage, sizeof(kTruncatedPage) - 1);
    return;
  }
  sendBuffer(code, "text/html; charset=utf-8", _buffer, length);
}

void WebServer::handleSettingsPage() noexcept {
  noteRequest("GET", "/settings");
  _requests.fetch_add(1, std::memory_order_relaxed);
  sendSettingsPage(200, nullptr, true);
}

void WebServer::handleSettingsSave() noexcept {
  noteRequest("POST", "/api/settings");
  _requests.fetch_add(1, std::memory_order_relaxed);

  // Форма отправляется как text/plain, поэтому тело целиком приходит в
  // аргументе plain: встроенный разбор полей формы ограничен по числу полей.
  const String& body = _http.arg("plain");
  settings::Settings candidate{};
  settings::FieldId failed_field = settings::FieldId::kNone;

  char message[160];
  if (body.length() == 0) {
    sendSettingsPage(400, "Пустая форма: значения не получены.", false);
    return;
  }
  if (!parseSettingsForm(body.c_str(), static_cast<size_t>(body.length()), candidate,
                         failed_field)) {
    formatFieldRejection(failed_field, message, sizeof(message));
    sendSettingsPage(400, message, false);
    return;
  }

  uint32_t sequence = 0;
  if (!_mailbox.submit(candidate, sequence)) {
    // Второй браузер не должен получить «полузапись»: пока цикл управления не
    // забрал предыдущую заявку, новая не принимается (план §P10).
    sendSettingsPage(409, "Сохранение уже выполняется. Повторите через секунду.", false);
    return;
  }

  SettingsResult result{};
  if (!waitForResult(sequence, result)) {
    sendSettingsPage(503, "Контроллер не ответил на заявку. Повторите попытку.", false);
    return;
  }

  switch (result.status) {
    case settings::ApplyStatus::kApplied:
      sendSettingsPage(200, "Настройки сохранены и введены в работу.", true);
      break;
    case settings::ApplyStatus::kUnchanged:
      sendSettingsPage(200, "Значения не изменились, запись не потребовалась.", true);
      break;
    case settings::ApplyStatus::kRejected:
      formatFieldRejection(result.field, message, sizeof(message));
      sendSettingsPage(400, message, false);
      break;
    case settings::ApplyStatus::kSaveFailed:
      sendSettingsPage(
          500, "Набор проверен, но записать его не удалось. Действуют прежние значения.", false);
      break;
  }
}

void WebServer::sendWifiPage(int code, const char* notice, bool notice_ok) noexcept {
  const StatusSnapshot snapshot = _store.copy();
  size_t length = 0;
  if (!formatWifiPage(snapshot, notice, notice_ok, _buffer, sizeof(_buffer), length)) {
    _truncations.fetch_add(1, std::memory_order_relaxed);
    sendBuffer(500, "text/html; charset=utf-8", kTruncatedPage, sizeof(kTruncatedPage) - 1);
    return;
  }
  sendBuffer(code, "text/html; charset=utf-8", _buffer, length);
}

void WebServer::handleWifiPage() noexcept {
  noteRequest("GET", "/wifi");
  _requests.fetch_add(1, std::memory_order_relaxed);
  sendWifiPage(200, nullptr, true);
}

void WebServer::handleWifiSetup() noexcept {
  noteRequest("POST", "/api/wifi/setup");
  _requests.fetch_add(1, std::memory_order_relaxed);
  static const char kAccepted[] = "Настройка сети доступна через USB-команду WIFI_SETUP.\n";
  sendBuffer(403, "text/plain; charset=utf-8", kAccepted, sizeof(kAccepted) - 1U);
}

void WebServer::handleWifiSave() noexcept {
  noteRequest("POST", "/api/wifi");
  _requests.fetch_add(1, std::memory_order_relaxed);
  const String& body = _http.arg("plain");
  WifiSettingsForm form{};
  const char* failed = nullptr;
  if (body.length() == 0 ||
      !parseWifiForm(body.c_str(), static_cast<size_t>(body.length()), form, failed)) {
    sendWifiPage(400, failed != nullptr ? failed : "Форма сети не разобрана.", false);
    return;
  }
  uint32_t sequence = 0;
  if (!_wifi_box.submit(form, sequence)) {
    sendWifiPage(409, "Сохранение сети уже выполняется. Повторите через секунду.", false);
    return;
  }
  WifiResult result{};
  if (!waitForWifiResult(sequence, result)) {
    sendWifiPage(503, "Контроллер не ответил на заявку сети. Повторите попытку.", false);
    return;
  }
  if (result.status == WifiApplyStatus::kApplied) {
    sendWifiPage(200, "Сетевые настройки сохранены. Контроллер переподключается.", true);
  } else if (result.status == WifiApplyStatus::kUnchanged) {
    sendWifiPage(200, "Сетевые настройки не изменились.", true);
  } else if (result.status == WifiApplyStatus::kSaveFailed) {
    sendWifiPage(500, "Сетевые настройки проверены, но записать их не удалось.", false);
  } else {
    sendWifiPage(400, wifiValidationMessage(result.error), false);
  }
}

void WebServer::sendMqttPage(int code, const char* notice, bool notice_ok) noexcept {
  const StatusSnapshot snapshot = _store.copy();
  size_t length = 0;
  if (!formatMqttPage(snapshot, notice, notice_ok, _buffer, sizeof(_buffer), length)) {
    _truncations.fetch_add(1, std::memory_order_relaxed);
    sendBuffer(500, "text/html; charset=utf-8", kTruncatedPage, sizeof(kTruncatedPage) - 1);
    return;
  }
  sendBuffer(code, "text/html; charset=utf-8", _buffer, length);
}

void WebServer::handleMqttPage() noexcept {
  noteRequest("GET", "/mqtt");
  _requests.fetch_add(1, std::memory_order_relaxed);
  sendMqttPage(200, nullptr, true);
}

void WebServer::handleMqttSave() noexcept {
  noteRequest("POST", "/api/mqtt");
  _requests.fetch_add(1, std::memory_order_relaxed);
  const String& body = _http.arg("plain");
  mqtt::MqttSettings candidate{};
  mqtt::FieldId failed_field = mqtt::FieldId::kNone;
  char message[160];
  if (body.length() == 0 ||
      !parseMqttForm(body.c_str(), static_cast<size_t>(body.length()), candidate, failed_field)) {
    formatMqttFieldRejection(failed_field, message, sizeof(message));
    sendMqttPage(400, message, false);
    return;
  }

  uint32_t sequence = 0;
  if (!_mqtt_box.submit(candidate, sequence)) {
    sendMqttPage(409, "Сохранение MQTT уже выполняется. Повторите через секунду.", false);
    return;
  }
  MqttResult result{};
  if (!waitForMqttResult(sequence, result)) {
    sendMqttPage(503, "Контроллер не ответил на заявку MQTT. Повторите попытку.", false);
    return;
  }
  switch (result.status) {
    case mqtt::ApplyStatus::kApplied:
      sendMqttPage(200, "Настройки MQTT сохранены и введены в работу.", true);
      break;
    case mqtt::ApplyStatus::kUnchanged:
      sendMqttPage(200, "Настройки MQTT не изменились.", true);
      break;
    case mqtt::ApplyStatus::kRejected:
      formatMqttFieldRejection(result.field, message, sizeof(message));
      sendMqttPage(400, message, false);
      break;
    case mqtt::ApplyStatus::kSaveFailed:
      sendMqttPage(500, "MQTT-настройки проверены, но записать их не удалось.", false);
      break;
  }
}

void WebServer::handleWaterQualityCalibration() noexcept {
  noteRequest("POST", "/api/water-quality/calibration");
  _requests.fetch_add(1, std::memory_order_relaxed);

  const String& body = _http.arg("plain");
  WaterQualityCalibrationCommand command{};
  if (body.length() == 0 || !parseWaterQualityCalibrationForm(
                                body.c_str(), static_cast<size_t>(body.length()), command)) {
    sendSettingsPage(400, "Калибровка отклонена: проверьте модуль, этап и значение раствора.",
                     false);
    return;
  }

  uint32_t sequence = 0;
  if (!_water_quality_box.submit(command, sequence)) {
    sendSettingsPage(409, "Калибровка уже запускается. Повторите через секунду.", false);
    return;
  }

  WaterQualityCalibrationResult result{};
  if (!waitForWaterQualityResult(sequence, result)) {
    sendSettingsPage(503, "Контроллер не ответил на заявку калибровки. Повторите попытку.", false);
    return;
  }
  if (result.status == WaterQualityCalibrationStatus::kAccepted) {
    sendSettingsPage(
        200, "Этап калибровки запущен. Следите за состоянием в этой странице и в диагностике.",
        true);
  } else {
    sendSettingsPage(400, "Модуль не принял этап калибровки. Проверьте подключение и раствор.",
                     false);
  }
}

bool WebServer::waitForResult(uint32_t sequence, SettingsResult& result) noexcept {
  // Ожидание ограничено задачей веба: цикл управления просыпается каждые 10 мс,
  // поэтому ответ приходит за десятки миллисекунд.
  const TickType_t step = pdMS_TO_TICKS(5);
  const uint32_t steps = kResultTimeoutMs / 5U;
  for (uint32_t attempt = 0; attempt < steps; ++attempt) {
    if (_mailbox.takeResult(sequence, result)) {
      return true;
    }
    vTaskDelay(step);
  }
  return _mailbox.takeResult(sequence, result);
}

bool WebServer::waitForWaterQualityResult(uint32_t sequence,
                                          WaterQualityCalibrationResult& result) noexcept {
  const TickType_t step = pdMS_TO_TICKS(5);
  const uint32_t steps = kResultTimeoutMs / 5U;
  for (uint32_t attempt = 0; attempt < steps; ++attempt) {
    if (_water_quality_box.takeResult(sequence, result)) {
      return true;
    }
    vTaskDelay(step);
  }
  return _water_quality_box.takeResult(sequence, result);
}

void WebServer::sendServicePage(int code, const char* notice, bool notice_ok) noexcept {
  const StatusSnapshot snapshot = _store.copy();
  size_t length = 0;
  if (!formatServicePage(snapshot, notice, notice_ok, _buffer, sizeof(_buffer), length)) {
    _truncations.fetch_add(1, std::memory_order_relaxed);
    sendBuffer(500, "text/html; charset=utf-8", kTruncatedPage, sizeof(kTruncatedPage) - 1);
    return;
  }
  sendBuffer(code, "text/html; charset=utf-8", _buffer, length);
}

void WebServer::handleServicePage() noexcept {
  noteRequest("GET", "/service");
  _requests.fetch_add(1, std::memory_order_relaxed);
  sendServicePage(200, nullptr, true);
}

void WebServer::handleServiceSave() noexcept {
  noteRequest("POST", "/api/service");
  _requests.fetch_add(1, std::memory_order_relaxed);

  const String& body = _http.arg("plain");
  ServiceAction action = ServiceAction::kAllOff;
  service::ServiceChannel channel = service::ServiceChannel::kFans;
  bool on = false;
  if (body.length() == 0 ||
      !parseServiceCommand(body.c_str(), static_cast<size_t>(body.length()), action, channel, on)) {
    sendServicePage(400, "Команда не разобрана. Обновите страницу и повторите.", false);
    return;
  }

  uint32_t sequence = 0;
  if (!_service_box.submit(action, channel, on, sequence)) {
    sendServicePage(409, "Очередь команд заполнена. Повторите через секунду.", false);
    return;
  }

  // Перезагрузка не подтверждается результатом: контроллер уйдёт в рестарт
  // раньше, чем цикл управления успеет его опубликовать. Ответ отправляется
  // сразу, иначе браузер ждал бы таймаут.
  if (action == ServiceAction::kReboot) {
    sendServicePage(200, "Контроллер перезагружается. Обновите страницу через 10 секунд.", true);
    return;
  }

  ServiceResult result{};
  if (!waitForServiceResult(sequence, result)) {
    sendServicePage(503, "Контроллер не ответил на команду. Повторите попытку.", false);
    return;
  }

  if (!result.accepted) {
    char message[160];
    formatServiceRejection(channel, result.reason, message, sizeof(message));
    sendServicePage(400, message, false);
    return;
  }

  char message[96];
  switch (action) {
    case ServiceAction::kExit:
      sendServicePage(200, "Сеанс завершён, управление передано автоматике.", true);
      break;
    case ServiceAction::kManualWatering:
      sendServicePage(200, "Разовый полив запущен по длительности текущей стадии.", true);
      break;
    case ServiceAction::kAllOff:
      sendServicePage(200, "Все каналы выключены.", true);
      break;
    case ServiceAction::kSetChannel:
      std::snprintf(message, sizeof(message), "%s %s.", serviceChannelLabel(channel),
                    on ? "включён вручную" : "выключен");
      sendServicePage(200, message, true);
      break;
    case ServiceAction::kReboot:
      // Обработано выше: результат не ожидается.
      break;
  }
}

bool WebServer::waitForServiceResult(uint32_t sequence, ServiceResult& result) noexcept {
  const TickType_t step = pdMS_TO_TICKS(5);
  const uint32_t steps = kResultTimeoutMs / 5U;
  for (uint32_t attempt = 0; attempt < steps; ++attempt) {
    if (_service_box.takeResult(sequence, result)) {
      return true;
    }
    vTaskDelay(step);
  }
  return _service_box.takeResult(sequence, result);
}

bool WebServer::waitForMqttResult(uint32_t sequence, MqttResult& result) noexcept {
  const TickType_t step = pdMS_TO_TICKS(5);
  const uint32_t steps = kResultTimeoutMs / 5U;
  for (uint32_t attempt = 0; attempt < steps; ++attempt) {
    if (_mqtt_box.takeResult(sequence, result)) {
      return true;
    }
    vTaskDelay(step);
  }
  return _mqtt_box.takeResult(sequence, result);
}

bool WebServer::waitForWifiResult(uint32_t sequence, WifiResult& result) noexcept {
  const TickType_t step = pdMS_TO_TICKS(5);
  const uint32_t steps = kResultTimeoutMs / 5U;
  for (uint32_t attempt = 0; attempt < steps; ++attempt) {
    if (_wifi_box.takeResult(sequence, result)) {
      return true;
    }
    vTaskDelay(step);
  }
  return _wifi_box.takeResult(sequence, result);
}

void WebServer::handleLogPage() noexcept {
  noteRequest("GET", "/log");
  _requests.fetch_add(1, std::memory_order_relaxed);

  log::LogRecord records[kLogPageRecords] = {};
  uint8_t count = 0;
  bool available = false;
  uint32_t bytes = 0;
  if (_journal != nullptr) {
    available = _journal->readTail(records, kLogPageRecords, count);
    bytes = _journal->bytes();
  }

  const StatusSnapshot snapshot = _store.copy();
  size_t length = 0;
  if (!formatLogPage(snapshot, records, count, available, bytes, _buffer, sizeof(_buffer),
                     length)) {
    _truncations.fetch_add(1, std::memory_order_relaxed);
    sendBuffer(500, "text/html; charset=utf-8", kTruncatedPage, sizeof(kTruncatedPage) - 1);
    return;
  }
  sendBuffer(200, "text/html; charset=utf-8", _buffer, length);
}

void WebServer::handleLogText() noexcept {
  noteRequest("GET", "/api/log");
  _requests.fetch_add(1, std::memory_order_relaxed);

  log::LogRecord records[kLogPageRecords] = {};
  uint8_t count = 0;
  if (_journal == nullptr || !_journal->readTail(records, kLogPageRecords, count)) {
    static const char kUnavailable[] = "Журнал недоступен.\n";
    sendBuffer(404, "text/plain; charset=utf-8", kUnavailable, sizeof(kUnavailable) - 1);
    return;
  }

  detail::TextBuffer text(_buffer, sizeof(_buffer));
  char line[log::kLogLineSize];
  for (uint8_t index = 0; index < count; ++index) {
    const uint16_t line_length = log::formatRecord(records[index], line, sizeof(line));
    if (line_length == 0 || !text.append(line)) {
      _truncations.fetch_add(1, std::memory_order_relaxed);
      static const char kTruncatedLog[] = "Журнал не поместился в буфер.\n";
      sendBuffer(500, "text/plain; charset=utf-8", kTruncatedLog, sizeof(kTruncatedLog) - 1);
      return;
    }
  }
  sendBuffer(200, "text/plain; charset=utf-8", _buffer, text.length());
}

void WebServer::handleLogBinary() noexcept {
  noteRequest("GET", "/log.bin");
  _requests.fetch_add(1, std::memory_order_relaxed);

  size_t length = 0;
  if (_journal == nullptr ||
      !_journal->readAll(reinterpret_cast<uint8_t*>(_buffer), sizeof(_buffer), length) ||
      length == 0) {
    static const char kEmptyLog[] = "Файл журнала пуст или недоступен.\n";
    sendBuffer(404, "text/plain; charset=utf-8", kEmptyLog, sizeof(kEmptyLog) - 1);
    return;
  }

  sendBuffer(200, "application/octet-stream", _buffer, length,
             "Content-Disposition: attachment; filename=log.bin\r\n");
}

void WebServer::handleFavicon() noexcept {
  _requests.fetch_add(1, std::memory_order_relaxed);
  // Пустой ответ: иконка не нужна, важен только код 204 вместо 404.
  sendBuffer(204, "image/x-icon", nullptr, 0);
}

bool WebServer::copyBodyField(const char* body, const char* key, char* out,
                              size_t capacity) noexcept {
  if (body == nullptr || key == nullptr || out == nullptr || capacity == 0) {
    return false;
  }
  const size_t key_length = std::strlen(key);
  const char* found = std::strstr(body, key);
  if (found == nullptr || (found != body && found[-1] != '\n')) {
    return false;
  }
  const char* value = found + key_length;
  if (*value != '=') {
    return false;
  }
  ++value;
  size_t length = 0;
  while (value[length] != '\0' && value[length] != '\n' && value[length] != '\r') {
    ++length;
  }
  if (length == 0 || length >= capacity) {
    return false;
  }
  std::memcpy(out, value, length);
  out[length] = '\0';
  return true;
}

bool WebServer::waitForUpdateResult(uint32_t sequence, update::UpdateResult& result) noexcept {
  const TickType_t step = pdMS_TO_TICKS(5);
  const uint32_t steps = kResultTimeoutMs / 5U;
  for (uint32_t attempt = 0; attempt < steps; ++attempt) {
    if (_update_box.takeResult(sequence, result)) {
      return true;
    }
    vTaskDelay(step);
  }
  return _update_box.takeResult(sequence, result);
}

bool WebServer::submitUpdateCommand(update::UpdateCommand& command,
                                    update::UpdateResult& result) noexcept {
  uint32_t sequence = 0;
  if (!_update_box.submit(command, sequence)) {
    return false;
  }
  return waitForUpdateResult(sequence, result);
}

void WebServer::sendUpdateResult(int code, const update::UpdateResult& result) noexcept {
  const int length = std::snprintf(
      _buffer, sizeof(_buffer),
      "{\"accepted\":%s,\"open_status\":%u,\"write_status\":%u,"
      "\"commit_status\":%u,\"session_id\":\"%s\",\"nonce\":\"%s\","
      "\"state\":%u,\"received_bytes\":%lu,\"expected_bytes\":%lu}",
      result.accepted ? "true" : "false", static_cast<unsigned>(result.open_status),
      static_cast<unsigned>(result.write_status), static_cast<unsigned>(result.commit_status),
      result.session.session_id, result.session.nonce, static_cast<unsigned>(result.status.state),
      static_cast<unsigned long>(result.status.received_bytes),
      static_cast<unsigned long>(result.status.expected_bytes));
  if (length <= 0 || static_cast<size_t>(length) >= sizeof(_buffer)) {
    sendBuffer(500, "application/json; charset=utf-8", nullptr, 0);
    return;
  }
  sendBuffer(code, "application/json; charset=utf-8", _buffer, static_cast<size_t>(length));
}

void WebServer::handleUpdateInfo() noexcept {
  noteRequest("GET", "/api/update/info");
  _requests.fetch_add(1, std::memory_order_relaxed);
  const StatusSnapshot snapshot = _store.copy();
  const int length = std::snprintf(_buffer, sizeof(_buffer),
                                   "{\"model\":\"Piranha ESP32 v2\",\"hardware_revision\":\"v2\","
                                   "\"device_id\":\"%s\","
                                   "\"firmware_version\":\"%s\",\"web_version\":\"%s\","
                                   "\"update_protocol_version\":1,\"image_upload_method\":\"POST\","
                                   "\"session_state\":\"managed_by_loop\","
                                   "\"rollback_supported\":%s}",
                                   snapshot.mqtt.device_id, snapshot.firmware, snapshot.web_version,
                                   update::kRollbackSupported ? "true" : "false");
  if (length <= 0 || static_cast<size_t>(length) >= sizeof(_buffer)) {
    sendBuffer(500, "application/json; charset=utf-8", nullptr, 0);
    return;
  }
  sendBuffer(200, "application/json; charset=utf-8", _buffer, static_cast<size_t>(length));
}

void WebServer::handleUpdateSession() noexcept {
  noteRequest("POST", "/api/update/session");
  _requests.fetch_add(1, std::memory_order_relaxed);
  const String& body = _http.arg("plain");
  std::memset(&_update_command, 0, sizeof(_update_command));
  _update_command.type = update::UpdateCommandType::kOpen;
  _update_command.now_ms = millis();
  if (!copyBodyField(body.c_str(), "pin", _update_command.pin, sizeof(_update_command.pin)) ||
      !copyBodyField(body.c_str(), "manifest", _update_command.manifest_json,
                     sizeof(_update_command.manifest_json)) ||
      !copyBodyField(body.c_str(), "signature", _update_command.signature_base64,
                     sizeof(_update_command.signature_base64))) {
    update::UpdateResult result{};
    result.accepted = false;
    result.open_status = update::SessionOpenStatus::kManifestInvalid;
    sendUpdateResult(400, result);
    return;
  }
  update::UpdateResult result{};
  if (!submitUpdateCommand(_update_command, result)) {
    sendBuffer(503, "application/json; charset=utf-8", nullptr, 0);
    return;
  }
  sendUpdateResult(result.accepted ? 200 : 400, result);
}

void WebServer::handleUpdateImageRequest() noexcept {
  noteRequest("POST", "/api/update/image");
  _requests.fetch_add(1, std::memory_order_relaxed);
  if (_update_upload_failed || _update_upload_sequence == 0) {
    if (_update_upload_failed) {
      sendUpdateResult(400, _update_upload_result);
    } else {
      sendBuffer(400, "application/json; charset=utf-8", nullptr, 0);
    }
    return;
  }
  static const char kAccepted[] = "{\"accepted\":true}";
  sendBuffer(200, "application/json; charset=utf-8", kAccepted, sizeof(kAccepted) - 1U);
  _update_upload_sequence = 0;
}

void WebServer::handleUpdateImage() noexcept {
  HTTPUpload& upload = _http.upload();
  if (upload.status == UPLOAD_FILE_START) {
    _update_upload_failed = false;
    _update_upload_sequence = 0;
    _update_upload_result = update::UpdateResult{};
    std::memset(_update_upload_session, 0, sizeof(_update_upload_session));
    const String session = _http.arg("session_id");
    if (session.length() == 0 || session.length() >= sizeof(_update_upload_session)) {
      _update_upload_failed = true;
      _update_upload_result.write_status = update::ImageWriteStatus::kWrongSession;
      return;
    }
    session.toCharArray(_update_upload_session, sizeof(_update_upload_session));
    return;
  }
  if (upload.status != UPLOAD_FILE_WRITE || _update_upload_failed) {
    if (upload.status == UPLOAD_FILE_ABORTED) {
      _update_upload_failed = true;
      _update_upload_result = update::UpdateResult{};
      _update_upload_result.write_status = update::ImageWriteStatus::kTransportAborted;
      abortUpdateUpload();
    }
    return;
  }
  if (upload.currentSize == 0 || upload.currentSize > update::kUpdateChunkSize) {
    _update_upload_failed = true;
    _update_upload_result = update::UpdateResult{};
    _update_upload_result.write_status = update::ImageWriteStatus::kTooLarge;
    abortUpdateUpload();
    return;
  }
  std::memset(&_update_command, 0, sizeof(_update_command));
  _update_command.type = update::UpdateCommandType::kWrite;
  _update_command.now_ms = millis();
  _update_command.chunk_length = static_cast<uint16_t>(upload.currentSize);
  // HTTPUpload owns this buffer until the callback returns. submitUpdateCommand()
  // waits for the control loop synchronously, so the pointer cannot outlive its
  // owner and no 4096-byte mailbox copy is needed.
  _update_command.chunk = upload.buf;
  std::memcpy(_update_command.session_id, _update_upload_session,
              sizeof(_update_command.session_id));
  update::UpdateResult result{};
  if (!submitUpdateCommand(_update_command, result) || !result.accepted) {
    _update_upload_failed = true;
    if (result.sequence == 0) {
      result.write_status = update::ImageWriteStatus::kStorageError;
    }
    _update_upload_result = result;
    abortUpdateUpload();
    return;
  }
  _update_upload_sequence = result.sequence;
}

void WebServer::abortUpdateUpload() noexcept {
  if (_update_upload_session[0] == '\0') {
    return;
  }
  std::memset(&_update_command, 0, sizeof(_update_command));
  _update_command.type = update::UpdateCommandType::kCancel;
  _update_command.now_ms = millis();
  std::memcpy(_update_command.session_id, _update_upload_session,
              sizeof(_update_command.session_id));
  update::UpdateResult result{};
  (void)submitUpdateCommand(_update_command, result);
  std::memset(_update_upload_session, 0, sizeof(_update_upload_session));
}

void WebServer::handleUpdateStatus() noexcept {
  noteRequest("GET", "/api/update/status");
  _requests.fetch_add(1, std::memory_order_relaxed);
  const String session = _http.arg("session_id");
  std::memset(&_update_command, 0, sizeof(_update_command));
  _update_command.type = update::UpdateCommandType::kStatus;
  _update_command.now_ms = millis();
  if (session.length() == 0 || session.length() >= sizeof(_update_command.session_id)) {
    sendBuffer(400, "application/json; charset=utf-8", nullptr, 0);
    return;
  }
  session.toCharArray(_update_command.session_id, sizeof(_update_command.session_id));
  update::UpdateResult result{};
  if (!submitUpdateCommand(_update_command, result)) {
    sendBuffer(503, "application/json; charset=utf-8", nullptr, 0);
    return;
  }
  sendUpdateResult(result.accepted ? 200 : 404, result);
}

void WebServer::handleUpdateCommit() noexcept {
  noteRequest("POST", "/api/update/commit");
  _requests.fetch_add(1, std::memory_order_relaxed);
  const String session = _http.arg("session_id");
  std::memset(&_update_command, 0, sizeof(_update_command));
  _update_command.type = update::UpdateCommandType::kCommit;
  _update_command.now_ms = millis();
  if (session.length() == 0 || session.length() >= sizeof(_update_command.session_id)) {
    sendBuffer(400, "application/json; charset=utf-8", nullptr, 0);
    return;
  }
  session.toCharArray(_update_command.session_id, sizeof(_update_command.session_id));
  update::UpdateResult result{};
  if (!submitUpdateCommand(_update_command, result)) {
    sendBuffer(503, "application/json; charset=utf-8", nullptr, 0);
    return;
  }
  sendUpdateResult(result.accepted ? 200 : 409, result);
}

void WebServer::handleUpdateCancel() noexcept {
  noteRequest("POST", "/api/update/cancel");
  _requests.fetch_add(1, std::memory_order_relaxed);
  const String session = _http.arg("session_id");
  std::memset(&_update_command, 0, sizeof(_update_command));
  _update_command.type = update::UpdateCommandType::kCancel;
  _update_command.now_ms = millis();
  if (session.length() == 0 || session.length() >= sizeof(_update_command.session_id)) {
    sendBuffer(400, "application/json; charset=utf-8", nullptr, 0);
    return;
  }
  session.toCharArray(_update_command.session_id, sizeof(_update_command.session_id));
  update::UpdateResult result{};
  if (!submitUpdateCommand(_update_command, result)) {
    sendBuffer(503, "application/json; charset=utf-8", nullptr, 0);
    return;
  }
  sendUpdateResult(result.accepted ? 200 : 404, result);
}

void WebServer::noteRequest(const char* method, const char* uri) noexcept {
  static uint16_t logged = 0;
  static uint32_t known_ips[kRequestLogIps] = {};
  static uint8_t known_count = 0;

  const uint32_t ip = static_cast<uint32_t>(_http.client().remoteIP());
  bool known = false;
  for (uint8_t index = 0; index < known_count; ++index) {
    if (known_ips[index] == ip) {
      known = true;
      break;
    }
  }
  if (!known && known_count < kRequestLogIps) {
    known_ips[known_count] = ip;
    ++known_count;
  }

  // Первые запросы логируются все: по ним видно, доходит ли телефон вообще.
  // Дальше — только с новых адресов, иначе Serial забивается опросом страницы.
  if (logged >= kRequestLogLimit && known) {
    return;
  }
  ++logged;
  const String address = _http.client().remoteIP().toString();
  // Адрес запоминается всегда, даже когда строка в Serial не пишется: по нему
  // снаружи видно, доходили ли запросы вообще.
  if (address.length() > 0 && address.length() < kIpTextLength) {
    address.toCharArray(_last_client, kIpTextLength);
  }
  Serial.printf(F("[web] %s %s from %s\n"), method, uri, address.c_str());
}

void WebServer::handleNotFound() noexcept {
  noteRequest("GET", _http.uri().c_str());
  _requests.fetch_add(1, std::memory_order_relaxed);
  if (_store.copy().wifi_provisioning) {
    static const char kProvisioningRedirect[] = "Настройка сети: /wifi\n";
    sendBuffer(302, "text/plain; charset=utf-8", kProvisioningRedirect,
               sizeof(kProvisioningRedirect) - 1U, "Location: /wifi\r\n");
    return;
  }
  sendBuffer(404, "text/html; charset=utf-8", kNotFoundPage, sizeof(kNotFoundPage) - 1);
}

}  // namespace web
}  // namespace hydro