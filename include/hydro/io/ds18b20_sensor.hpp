#pragma once

#include <DallasTemperature.h>
#include <OneWire.h>
#include <cstdint>

#include "hydro/sensors/line_probe.hpp"
#include "hydro/sensors/poll_schedule.hpp"
#include "hydro/sensors/sensor_interfaces.hpp"
#include "hydro/sensors/temperature.hpp"

namespace hydro {
namespace io {

/// @brief Пин шины 1-Wire по умолчанию.
///
/// @details GPIO25 — исходный контакт проекта (Б3); заказчик вернул провод датчика
/// на него 2026-11-22 после проверки на GPIO19. Годятся только контакты
/// ввода-вывода; GPIO34–39 для 1-Wire непригодны (только вход, без выходного
/// драйвера и подтяжки), GPIO16/17 обычно заняты линиями Flash/PSRAM.
/// Переопределяется флагом сборки (`-DHYDRO_ONEWIRE_PIN=19`), чтобы проверить
/// другой контакт без правки кода.
#ifndef HYDRO_ONEWIRE_PIN
#define HYDRO_ONEWIRE_PIN 25
#endif

/// @brief Датчик температуры жидкости DS18B20 на шине 1-Wire (GPIO25).
///
/// @details Преобразование выполняется без блокировки цикла: запрос выдаётся
/// сразу, а результат читается, когда драйвер сообщает о готовности. Иначе
/// ожидание 750 мс останавливало бы управление нагрузками.
class Ds18b20Sensor : public sensors::TemperatureSensor {
public:
  /// @brief Пин шины 1-Wire.
  static constexpr uint8_t kPin = HYDRO_ONEWIRE_PIN;

  // Пин нельзя переназначить «на глаз»: ошибка сборки дешевле молча
  // неработающего датчика. GPIO6–11 заняты Flash; GPIO34–39 (в том числе
  // GPIO34/35) — только вход: у них нет выходного драйвера, поэтому мастер не
  // может прижать линию к нулю и выдать импульс сброса. 1-Wire на них невозможен
  // без внешнего транзистора, и внутренней подтяжки у них тоже нет.
  static_assert(HYDRO_ONEWIRE_PIN <= 39, "1-Wire pin must be a GPIO number 0..39");
  static_assert(HYDRO_ONEWIRE_PIN < 6 || HYDRO_ONEWIRE_PIN > 11, "GPIO6-11 are used by flash");
  static_assert(HYDRO_ONEWIRE_PIN != 34 && HYDRO_ONEWIRE_PIN != 35,
                "GPIO34/35 are input-only: they cannot pull the 1-Wire line low, use GPIO25/19/18");
  static_assert(HYDRO_ONEWIRE_PIN < 36, "GPIO36-39 are input-only as well, unusable for 1-Wire");

  /// @brief Разрешение датчика, бит.
  static constexpr uint8_t kResolutionBits = 12;

  /// @brief Пауза после смены режима пина перед чтением уровня, мкс.
  static constexpr uint16_t kLineSettleUs = 50;

  Ds18b20Sensor() noexcept;

  /// @brief Инициализировать шину и найти датчики.
  /// @return true, если найден хотя бы один датчик.
  bool begin();

  /// @brief Число найденных датчиков.
  [[nodiscard]] uint8_t deviceCount() const noexcept { return _device_count; }

  /// @brief Был ли импульс присутствия при последней попытке поиска.
  [[nodiscard]] bool presence() const noexcept { return _presence; }

  /// @brief Состояние линии в покое при последнем поиске: подтверждена ли подтяжка.
  [[nodiscard]] sensors::LineState lineState() const noexcept { return _line_state; }

  /// @brief Питается ли датчик от линии данных (паразитное питание).
  ///
  /// @details Единственный способ узнать, подключён ли вывод питания датчика, не
  /// беря мультиметр: DS18B20 сам сообщает об этом командой READ POWER SUPPLY.
  [[nodiscard]] bool parasite() const noexcept { return _parasite; }

  /// @brief Сколько раз шину сбрасывали в поисках импульса присутствия.
  [[nodiscard]] uint32_t resetTries() const noexcept { return _reset_tries; }

  /// @brief Сколько сбросов дали импульс присутствия.
  ///
  /// @details Отношение `resetHits()` к `resetTries()` отделяет «датчик молчит
  /// всегда» (питание, провод, мёртвый датчик) от «отвечает через раз»
  /// (контакт, перегрузка линии). Это дешевле осциллографа и не требует
  /// дополнительных обращений к шине: считаются уже выполняемые сбросы.
  [[nodiscard]] uint32_t resetHits() const noexcept { return _reset_hits; }

  /// @brief Сколько повторных поисков прошли до конца и не нашли устройство.
  [[nodiscard]] uint32_t searchFails() const noexcept { return _search_fails; }

  /// @brief Состояние шины по последнему поиску.
  [[nodiscard]] sensors::TemperatureBus busState() const noexcept;

  /// @brief Запустить преобразование (неблокирующе).
  /// @return true, если запрос выдан.
  bool startConversion() override;

  /// @brief Готово ли преобразование.
  [[nodiscard]] bool isConversionDone() const noexcept override;
  /// @brief Прочитать результат последнего преобразования.
  /// @param out Температура в десятых долях градуса.
  /// @return Исход проверки значения.
  [[nodiscard]] sensors::TempStatus readConversion(int16_t& out) noexcept override;

  /// @brief Как часто повторять поиск, пока датчик не найден, мс.
  ///
  /// @details Поиск — единственный способ увидеть датчик, подключённый после
  /// старта: `getDeviceCount()` у DallasTemperature возвращает кэш `begin()`,
  /// поэтому без повторного поиска «датчик не отвечает» оставалось бы навсегда.
  static constexpr uint32_t kRescanIntervalMs = 5000;

  /// @brief Сколько раз повторять ROM-поиск за один цикл, если датчик не нашёлся.
  ///
  /// @details При «на грани» шине (плохой контакт, слабый уровень нуля) импульс
  /// присутствия проходит, а биты адреса теряются: один поиск может не найти
  /// устройство, следующий — найти. Несколько попыток подряд дешевле, чем ждать
  /// следующего цикла в 5 секунд.
  static constexpr uint8_t kSearchAttempts = 3;

  /// @brief Сколько раз пытаться получить импульс присутствия за один цикл.
  ///
  /// @details Если линия «на грани» (например, подтяжка сильнее паспортной при
  /// питании 5 В), датчик выдаёт импульс редко. Несколько сбросов подряд ловят
  /// его чаще, чем один: датчик остаётся в работе, пока подтяжка не исправлена.
  static constexpr uint8_t kPresenceAttempts = 4;

  /// @brief Сколько раз пытались снять залипание линии удержанием её в нуле.
  [[nodiscard]] uint8_t recoveryAttempts() const noexcept { return _recovery_attempts; }

  /// @brief Сколько попыток восстановления завершились успехом (линия поднялась).
  [[nodiscard]] uint8_t recoverySuccesses() const noexcept { return _recovery_successes; }

  /// @brief Чем линия держится снаружи, без учёта внутренней подтяжки платы.
  ///
  /// @details Внутренняя подтяжка маскирует внешнюю схему: модуль в `PULL_DOWN`
  /// читается высоким, пока контроллер включает `INPUT_PULLUP`. Это измерение
  /// показывает, что делает сама цепь.
  [[nodiscard]] sensors::LineWiring lineWiring() const noexcept { return _line_wiring; }

  /// @brief Сколько раз температуру читали напрямую, без ROM-поиска.
  ///
  /// @details На шине один датчик, поэтому адрес не обязателен: SKIP ROM и чтение
  /// скрэтпада работают, даже когда ROM-поиск не проходит из-за «на грани» шины.
  [[nodiscard]] uint32_t directReads() const noexcept { return _direct_reads; }

  /// @brief Сколько прямых чтений дали достоверную температуру (CRC сошёлся).
  [[nodiscard]] uint32_t directHits() const noexcept { return _direct_hits; }

  /// @brief Последний прочитанный скрэтпад (9 байт), даже если CRC не сошёлся.
  ///
  /// @details Единственный способ отличить «датчик ответил нулями» от «датчик не
  /// ответил вообще»: при верном CRC, но нулевых байтах температуры видно, что
  /// адресные байты скрэтпада прочитались правильно, а преобразование не прошло.
  [[nodiscard]] const uint8_t* lastScratchpad() const noexcept { return _scratchpad; }

  /// @brief Длительность удержания линии в нуле при восстановлении, мс.
  ///
  /// @details Паспортный импульс сброса — 480 мкс. Удержание в 5 мс заведомо
  /// перекрывает его и обесточивает датчик на паразитном питании: именно это
  /// снимает залипание. Больше не нужно, а большее время на аварийной линии
  /// напрасно занимает цикл.
  static constexpr uint16_t kRecoveryHoldMs = 5;

  /// @brief Пауза после отпускания линии, мс: датчику нужно время запитываться.
  static constexpr uint16_t kRecoverySettleMs = 10;

private:
  /// @brief Вернуть пин 1-Wire в режим покоя: вход с внутренней подтяжкой.
  ///
  /// @details Замеры линии (`probeLine`, `measureLineWiring`) оставляют пин без
  /// подтяжки — иначе уровень покоя ничего не говорит о внешней цепи. Работать в
  /// таком режиме нельзя: при прямом подключении датчика внешнего резистора нет, и
  /// линия без подтяжки читается нулями. После каждого замера режим возвращается.
  void restoreLineIdle() noexcept;

  /// @brief Попытаться снять залипание линии: удержать её в нуле и отпустить.
  /// @return true, если после отпускания линия поднялась.
  bool recoverFromHeldLow();

  /// @brief Запустить преобразование напрямую, без ROM-поиска (SKIP ROM).
  /// @return true, если запрос выдан.
  bool startDirectConversion();

  /// @brief Прочитать результат прямого преобразования и проверить CRC.
  [[nodiscard]] sensors::TempStatus readDirectConversion(int16_t& out) noexcept;

  /// @brief Измерить уровень линии в покое и оценить достоверность подтяжки.
  /// @return Состояние линии; пин остаётся во входе без подтяжки.
  sensors::LineState probeLine();

  /// @brief Повторить поиск, если пора и если на шине есть импульс присутствия.
  /// @return true, если датчик найден.
  bool rescanIfPresent();

  OneWire _wire;
  /// @details mutable: DallasTemperature не помечает isConversionComplete()
  /// константным, хотя запрос состояния не меняет данные на шине.
  mutable DallasTemperature _sensors;
  uint8_t _device_count;
  bool _conversion_pending;
  bool _presence;                    ///< Импульс присутствия при последнем поиске.
  bool _parasite;                    ///< Датчик питается от линии данных.
  uint32_t _conversion_started_ms;   ///< Момент выдачи запроса на преобразование.
  uint32_t _reset_tries;             ///< Сколько раз сбрасывали шину в поисках датчика.
  uint32_t _reset_hits;              ///< Сколько сбросов дали импульс присутствия.
  uint32_t _search_fails;            ///< Поиски с импульсом, но без найденного устройства.
  sensors::LineState _line_state;    ///< Достоверность подтяжки при последнем поиске.
  sensors::LineWiring _line_wiring;  ///< Чем линия держится снаружи.
  uint8_t _recovery_attempts;        ///< Попыток снять залипание линии за сеанс.
  uint8_t _recovery_successes;       ///< Из них удачных.
  bool _direct_pending;              ///< Идёт прямое преобразование без ROM-поиска.
  uint32_t _direct_reads;            ///< Сколько раз читали напрямую.
  uint32_t _direct_hits;             ///< Сколько прямых чтений дали CRC-совпадение.
  uint8_t _scratchpad[9];            ///< Последние прочитанные байты скрэтпада.
  sensors::PollSchedule _rescan;     ///< Ограничитель частоты повторного поиска.
};

}  // namespace io
}  // namespace hydro