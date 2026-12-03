#pragma once

#include <cstdint>

#include "hydro/log/log_ring.hpp"
#include "hydro/log/log_sink.hpp"
#include "hydro/time/date_time.hpp"

namespace hydro {
namespace log {

/// @brief Максимум приёмников: Serial, Telnet и файл.
constexpr uint8_t kMaxSinks = 3;

/// @brief Окно подавления повторов одного и того же события.
///
/// @details Журнал вызывается из цикла, поэтому одно и то же состояние может
/// прийти несколько раз подряд. Повтор с тем же кодом и аргументом внутри окна
/// не пишется: журнал должен показывать переходы, а не частоту вызовов.
constexpr uint32_t kRepeatSuppressMs = 1000;

/// @brief Журнал: кольцо в RAM плюс вывод в приёмники.
///
/// @details Единственная точка записи событий. Журнал — наблюдатель: он не
/// возвращает решений и не влияет на управление нагрузками. Ни одна ветка
/// управления не зависит от того, удалось ли записать событие.
class LogManager {
public:
  /// @brief Добавляет приёмник. Больше `kMaxSinks` не принимается.
  /// @return `true`, если приёмник добавлен.
  bool addSink(LogSink* sink) noexcept;

  /// @brief Записывает событие в кольцо и во все приёмники.
  /// @param now_ms Текущее `millis()`.
  /// @param code Код события.
  /// @param value Числовой аргумент; у кодов без аргумента игнорируется.
  /// @return `true`, если запись сделана; `false`, если подавлен повтор.
  bool log(uint32_t now_ms, EventCode code, int16_t value = 0) noexcept;

  /// @brief Сообщить текущее местное время для отметок в записях.
  ///
  /// @details Вызывается из цикла перед записью событий. Пока время
  /// недостоверно, передаётся `reliable = false`, и записи получают отметку
  /// «время неизвестно»: подставлять догадку в журнал нельзя.
  ///
  /// @param reliable Время достоверно.
  /// @param local Местное время установки; читается только при `reliable`.
  void setClock(bool reliable, const time::DateTime& local) noexcept;

  /// @brief Кольцо записей.
  [[nodiscard]] const LogRing& ring() const noexcept;

  /// @brief Сколько повторов подавлено с момента запуска.
  [[nodiscard]] uint32_t suppressedTotal() const noexcept;

  /// @brief Сбрасывает состояние подавления повторов.
  ///
  /// @details Нужен после перезагрузки настроек и в тестах, чтобы следующее
  /// событие гарантированно попало в журнал.
  void resetRepeatFilter() noexcept;

private:
  void notify(const char* line, uint16_t length) noexcept;

  LogRing _ring;
  LogSink* _sinks[kMaxSinks] = {};
  uint8_t _sink_count = 0;
  uint32_t _suppressed = 0;

  bool _has_last = false;
  uint16_t _last_code = 0;
  int16_t _last_value = 0;
  uint32_t _last_time_ms = 0;
  uint32_t _clock_seconds = 0;  ///< Местное время записей; 0 — неизвестно.
  char _line[kLogLineSize] = {};
};

}  // namespace log
}  // namespace hydro