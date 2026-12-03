#pragma once

#include <cstdint>

namespace hydro {
namespace net {

/// @brief Статистика канала связи (план §P7.3).
///
/// @details Чистая логика: не вызывает `WiFi`, поэтому проверяется host-тестами.
/// Нужна, чтобы журнал и Serial показывали не только факт потери связи, но и её
/// длительность: критерий этапа P7 — «отключение роутера на 5 минут не
/// останавливает автоматику, связь восстанавливается без перезагрузки».
///
/// Все интервалы считаются через `(uint32_t)(now - then)`, поэтому переполнение
/// `millis()` не искажает результат.
class LinkStats {
public:
  LinkStats() noexcept;

  /// @brief Учесть текущее состояние связи.
  /// @param now_ms Текущее значение millis().
  /// @param connected Связь установлена.
  ///
  /// @details Вызывается на каждом проходе цикла. Смена состояния фиксируется
  /// один раз, повторные вызовы с тем же значением ничего не меняют.
  void update(uint32_t now_ms, bool connected) noexcept;

  /// @brief Связь установлена на текущем проходе.
  [[nodiscard]] bool isConnected() const noexcept { return _connected; }

  /// @brief Сколько раз связь устанавливалась.
  [[nodiscard]] uint32_t connectCount() const noexcept { return _connect_count; }

  /// @brief Сколько раз связь терялась после установления.
  [[nodiscard]] uint32_t disconnectCount() const noexcept { return _disconnect_count; }

  /// @brief Суммарное время в соединении, мс.
  [[nodiscard]] uint32_t totalConnectedMs(uint32_t now_ms) const noexcept;

  /// @brief Длительность текущей потери связи, мс; 0, если связь есть.
  [[nodiscard]] uint32_t currentOutageMs(uint32_t now_ms) const noexcept;

  /// @brief Наибольшая зафиксированная потеря связи, мс.
  [[nodiscard]] uint32_t longestOutageMs() const noexcept { return _longest_outage_ms; }

  /// @brief Сколько длилась последняя завершённая потеря связи, мс.
  [[nodiscard]] uint32_t lastOutageMs() const noexcept { return _last_outage_ms; }

private:
  bool _connected;
  bool _ever_connected;
  uint32_t _connect_count;
  uint32_t _disconnect_count;
  uint32_t _state_since_ms;
  uint32_t _accumulated_connected_ms;
  uint32_t _longest_outage_ms;
  uint32_t _last_outage_ms;
};

}  // namespace net
}  // namespace hydro