#pragma once

#include <cstdint>

namespace hydro {
namespace sensors {

/// @brief Стандартный адрес и пины AHT10 в этой установке.
constexpr uint8_t kAht10Address = 0x38;
constexpr uint8_t kAht10SdaPin = 21;
constexpr uint8_t kAht10SclPin = 22;

/// @brief Исход измерения температуры воздуха и влажности.
enum class ClimateStatus : uint8_t {
  kNoData = 0,
  kOk,
  kDisconnected,
  kOutOfRange,
};

/// @brief Снимок показаний AHT10 для веба и MQTT.
struct ClimateSnapshot {
  ClimateStatus status;
  int16_t temperature_c10;
  uint16_t humidity_centi_percent;
  bool suspect;
  uint32_t grace_remaining_ms;
  uint32_t reads;
  uint32_t updates;
  uint32_t failures;
};

/// @brief Проверить показания AHT10 и перевести их в целочисленный формат.
/// @param temperature_c Температура воздуха, °C.
/// @param humidity_percent Относительная влажность, %.
/// @param out Проверенное показание.
/// @return `kOk`, если оба значения находятся в допустимом диапазоне.
[[nodiscard]] ClimateStatus convertReading(float temperature_c, float humidity_percent,
                                           ClimateSnapshot& out) noexcept;

/// @brief Текстовый токен состояния климата для JSON.
[[nodiscard]] const char* toString(ClimateStatus status) noexcept;

/// @brief Чистая логика удержания последнего достоверного измерения.
class ClimateLogic final {
public:
  /// @brief Окно удержания значения после сбоя, мс.
  static constexpr uint32_t kGraceMs = 10u * 60u * 1000u;

  ClimateLogic() noexcept;

  /// @brief Учесть один результат опроса.
  /// @param status Исход проверки.
  /// @param temperature_c Температура, если чтение прошло.
  /// @param humidity_percent Влажность, если чтение прошло.
  /// @param now_ms Текущее `millis()`.
  void update(ClimateStatus status, float temperature_c, float humidity_percent,
              uint32_t now_ms) noexcept;

  /// @brief Текущий снимок.
  [[nodiscard]] const ClimateSnapshot& snapshot() const noexcept { return _snapshot; }

  /// @brief Остаток окна удержания.
  [[nodiscard]] uint32_t graceRemainingMs(uint32_t now_ms) const noexcept;

private:
  ClimateSnapshot _snapshot;
  bool _has_data;
  uint32_t _suspect_since_ms;
};

}  // namespace sensors
}  // namespace hydro