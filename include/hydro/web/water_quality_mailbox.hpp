#pragma once

#include <atomic>
#include <cstdint>

#include "hydro/sensors/water_quality.hpp"

namespace hydro {
namespace web {

/// @brief Заявка на один этап калибровки pH/TDS.
struct WaterQualityCalibrationCommand {
  sensors::WaterQualityChannel channel;
  uint8_t stage;
  uint16_t value;
};

/// @brief Исход принятия заявки на калибровку.
enum class WaterQualityCalibrationStatus : uint8_t {
  kAccepted = 0,
  kRejected,
};

/// @brief Результат принятия заявки управляющим циклом.
struct WaterQualityCalibrationResult {
  uint32_t sequence;
  WaterQualityCalibrationStatus status;
};

/// @brief Однослотовая очередь web → loop для калибровки датчиков.
class WaterQualityMailbox final {
public:
  /// @brief Положить заявку.
  /// @param command Этап и известное значение раствора.
  /// @param sequence Номер заявки.
  /// @return false, если предыдущая заявка ещё не забрана.
  bool submit(const WaterQualityCalibrationCommand& command, uint32_t& sequence) noexcept;

  /// @brief Забрать заявку в управляющем цикле.
  /// @param command Полученная заявка.
  /// @param sequence Номер заявки.
  /// @return false, если очередь пуста.
  bool take(WaterQualityCalibrationCommand& command, uint32_t& sequence) noexcept;

  /// @brief Опубликовать результат исполнения.
  void publishResult(const WaterQualityCalibrationResult& result) noexcept;

  /// @brief Забрать результат именно своей заявки.
  bool takeResult(uint32_t sequence, WaterQualityCalibrationResult& result) noexcept;

private:
  void lock() const noexcept;
  void unlock() const noexcept;

  mutable std::atomic<bool> _busy{false};
  bool _has_request = false;
  WaterQualityCalibrationCommand _request{};
  uint32_t _request_sequence = 0;
  uint32_t _next_sequence = 1;
  bool _has_result = false;
  WaterQualityCalibrationResult _result{};
};

}  // namespace web
}  // namespace hydro