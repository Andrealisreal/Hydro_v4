#pragma once

#include <cstdint>

namespace hydro {
namespace sensors {

/// @brief Исход последнего чтения датчика качества воды.
enum class WaterQualityStatus : uint8_t {
  kNoData = 0,
  kOk,
  kDisconnected,
  kOutOfRange,
};

/// @brief Канал, для которого запускается калибровка.
enum class WaterQualityChannel : uint8_t {
  kPh = 0,
  kTds,
};

/// @brief Состояние калибровки одного модуля.
struct CalibrationSnapshot {
  uint8_t stage;
  uint8_t info;
  bool active;
  bool result_known;
  bool result_ok;
};

/// @brief Значения pH и TDS, доступные вебу и MQTT.
///
/// @details Все величины представлены целыми числами, чтобы снимок можно было
/// безопасно копировать между задачами. `tds_ppm` — явный расчёт по шкале 500:
/// EC в мСм/см умножается на 500.
struct WaterQualitySnapshot {
  WaterQualityStatus ph_status;
  int16_t ph_milli;
  bool ph_present;
  bool ph_stable;
  uint8_t ph_version;
  uint16_t ph_known_milli[2];
  uint16_t ph_ky_milli;
  uint16_t ph_vstp_centi_mv;
  uint16_t ph_phn_milli;
  uint16_t ph_vin_millivolt;
  uint16_t ph_vout_millivolt;
  uint16_t ph_vn_millivolt;
  CalibrationSnapshot ph_calibration;

  WaterQualityStatus tds_status;
  bool tds_present;
  uint16_t tds_ppm;
  uint16_t tds_module_ppm;
  uint32_t tds_ec_milli_mscm;
  uint32_t tds_s_milli_mscm;
  uint32_t tds_ro_ohm;
  uint16_t tds_vout_millivolt;
  int16_t tds_temperature_c10;
  uint8_t tds_version;
  uint16_t tds_known_ppm[2];
  uint16_t tds_frequency_hz;
  uint16_t tds_kp_centi;
  CalibrationSnapshot tds_calibration;

  uint32_t reads;
  uint32_t updates;
  uint32_t failures;
  uint32_t last_update_ms;
};

/// @brief Проверить и округлить показание pH.
/// @param value Показание в диапазоне 0…14.
/// @param out Тысячные доли pH.
/// @return true, если значение конечное и находится в диапазоне.
[[nodiscard]] bool convertPh(float value, int16_t& out) noexcept;

/// @brief Пересчитать EC по шкале 500 в PPM.
/// @param ec_mscm Электропроводность в мСм/см.
/// @param out Концентрация в ppm.
/// @return true, если значение конечное и помещается в uint16_t.
[[nodiscard]] bool calculatePpm500(float ec_mscm, uint16_t& out) noexcept;

/// @brief Текстовый токен состояния качества воды.
[[nodiscard]] const char* toString(WaterQualityStatus status) noexcept;

}  // namespace sensors
}  // namespace hydro