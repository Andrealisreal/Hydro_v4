#pragma once

#include <cstdint>

namespace hydro {
namespace diag {

/// @brief Действие, которое цикл управления выполняет на границе окна.
enum class WifiImpactAction : uint8_t {
  kNone = 0,     ///< Границы нет, продолжается текущее окно.
  kSuspendWifi,  ///< Выключить радио: начинается окно «без Wi-Fi».
  kResumeWifi,   ///< Включить радио: начинается окно «с Wi-Fi».
  kFinished,     ///< Опыт закончен, радио остаётся включённым.
};

/// @brief Одно окно опыта.
struct WifiImpactPhase {
  bool wifi_on;          ///< Радио включено в этом окне.
  uint32_t duration_ms;  ///< Длительность окна, мс.
};

/// @brief Число окон опыта.
constexpr uint8_t kWifiImpactPhaseCount = 4;

/// @brief Расписание опыта: два окна с радио, два без, попарно.
///
/// @details Окна чередуются, а не идут подряд, чтобы дрейф температуры и
/// «разогрев» линии не выглядели эффектом Wi-Fi. Суммарно 20 минут.
extern const WifiImpactPhase kWifiImpactPhases[kWifiImpactPhaseCount];

/// @brief Доля удачных чтений в промилле: 0…1000.
///
/// @details Проценты для этой задачи бесполезны: при 2 попаданиях на 800
/// попыток процент равен нулю, и журнал показывает `diag/result 0` независимо
/// от того, есть разница между окнами или нет. Промилле сохраняют значащие
/// цифры (0,25 % = 2 ‰).
///
/// @param reads Сколько было прямых чтений за окно.
/// @param hits Сколько из них дали верный CRC.
/// @return Доля в промилле, 0…1000; при нулевом числе чтений — 0.
[[nodiscard]] int16_t hitRatePerMille(uint32_t reads, uint32_t hits) noexcept;

/// @brief Результат одного шага: действие и номер завершившегося окна.
struct WifiImpactStep {
  WifiImpactAction action;  ///< Что сделать.
  uint8_t finished_phase;   ///< Окно, которое только что закончилось.
};

/// @brief Расписание опыта «влияет ли Wi-Fi на 1-Wire».
///
/// @details Чистая логика без Arduino: время приходит параметром, поэтому
/// расписание проверяется host-тестами. Счётчики датчика ведёт вызывающий код:
/// на границе окна он снимает дельты и пишет их в журнал.
///
/// Зачем опыт: на ESP32 радио работает в отдельной задаче и отбирает процессор,
/// а 1-Wire держится на задержках в микросекундах. Если дело в этом, доля
/// удачных чтений без радио вырастет на порядок.
class WifiImpactPlan {
public:
  /// @brief Запустить расписание с первого окна.
  /// @param now_ms Текущее значение millis().
  void begin(uint32_t now_ms) noexcept;

  /// @brief Продвинуть расписание. Вызывается из loop().
  /// @param now_ms Текущее значение millis().
  /// @return Действие и номер завершившегося окна; `kNone`, если границы нет.
  [[nodiscard]] WifiImpactStep update(uint32_t now_ms) noexcept;

  /// @brief Опыт закончен.
  [[nodiscard]] bool isFinished() const noexcept { return _finished; }

  /// @brief Номер текущего окна, 0…kWifiImpactPhaseCount-1.
  [[nodiscard]] uint8_t phaseIndex() const noexcept { return _index; }

  /// @brief Радио должно быть включено прямо сейчас.
  [[nodiscard]] bool isWifiOn() const noexcept;

  /// @brief Остаток текущего окна, мс; 0 — окно не идёт или опыт закончен.
  [[nodiscard]] uint32_t remainingMs(uint32_t now_ms) const noexcept;

private:
  uint8_t _index;
  uint32_t _started_ms;
  bool _finished;
  bool _begun;
};

}  // namespace diag
}  // namespace hydro
