#include "hydro/io/iarduino_water_quality_sensor.hpp"

#include <cmath>

namespace hydro {
namespace io {
namespace {

uint16_t toU16(float value, float scale) noexcept {
  if (!std::isfinite(value) || value <= 0.0f) {
    return 0;
  }
  const float converted = value * scale;
  return converted >= 65535.0f ? 65535u : static_cast<uint16_t>(converted + 0.5f);
}

uint32_t toU32(float value, float scale) noexcept {
  if (!std::isfinite(value) || value <= 0.0f) {
    return 0;
  }
  const float converted = value * scale;
  return converted >= 4294967295.0f ? 0xFFFFFFFFu : static_cast<uint32_t>(converted + 0.5f);
}

}  // namespace

IarduinoWaterQualitySensor::IarduinoWaterQualitySensor() noexcept
    : _ph(kPhAddress),
      _tds(kTdsAddress),
      _snapshot{},
      _last_poll_ms(0),
      _ph_calibration_active(false),
      _tds_calibration_active(false) {
  resetSnapshot();
}

void IarduinoWaterQualitySensor::resetSnapshot() noexcept {
  _snapshot = {};
  _snapshot.ph_status = sensors::WaterQualityStatus::kNoData;
  _snapshot.tds_status = sensors::WaterQualityStatus::kNoData;
  _snapshot.ph_calibration = {};
  _snapshot.tds_calibration = {};
}

bool IarduinoWaterQualitySensor::begin() {
  resetSnapshot();
  _last_poll_ms = 0;
  _ph_calibration_active = false;
  _tds_calibration_active = false;

  const bool ph_found = _ph.begin(&Wire);
  const bool tds_found = _tds.begin(&Wire);
  _snapshot.ph_present = ph_found;
  _snapshot.ph_status =
      ph_found ? sensors::WaterQualityStatus::kNoData : sensors::WaterQualityStatus::kDisconnected;
  _snapshot.tds_status =
      tds_found ? sensors::WaterQualityStatus::kNoData : sensors::WaterQualityStatus::kDisconnected;
  _snapshot.tds_present = tds_found;

  // Шкала 500 — коэффициент EC→TDS, который хранится в самом модуле.
  if (tds_found) {
    (void)_tds.setKp(kPpmScale500 / 1000.0f);
  }
  return ph_found || tds_found;
}

void IarduinoWaterQualitySensor::update(uint32_t now_ms, int16_t temperature_c10,
                                        bool temperature_valid) {
  if (static_cast<uint32_t>(now_ms - _last_poll_ms) < kPollMs && _last_poll_ms != 0) {
    updateCalibration();
    return;
  }
  _last_poll_ms = now_ms;
  ++_snapshot.reads;

  readPh();
  readTds(temperature_c10, temperature_valid);
  updateCalibration();
  _snapshot.last_update_ms = now_ms;
}

void IarduinoWaterQualitySensor::readPh() {
  if (!_snapshot.ph_present) {
    _snapshot.ph_status = sensors::WaterQualityStatus::kDisconnected;
    return;
  }

  const float value = _ph.getPH();
  int16_t ph_milli = 0;
  if (!sensors::convertPh(value, ph_milli)) {
    _snapshot.ph_status = sensors::WaterQualityStatus::kOutOfRange;
    ++_snapshot.failures;
    return;
  }

  _snapshot.ph_milli = ph_milli;
  _snapshot.ph_status = sensors::WaterQualityStatus::kOk;
  _snapshot.ph_stable = _ph.getStability();
  _snapshot.ph_version = _ph.getVersion();
  _snapshot.ph_known_milli[0] = toU16(_ph.getKnownPH(1), 1000.0f);
  _snapshot.ph_known_milli[1] = toU16(_ph.getKnownPH(2), 1000.0f);
  _snapshot.ph_ky_milli = toU16(_ph.getKy(), 1000.0f);
  _snapshot.ph_vstp_centi_mv = toU16(_ph.getVstp(), 100.0f);
  _snapshot.ph_phn_milli = toU16(_ph.getPHn(), 1000.0f);
  _snapshot.ph_vin_millivolt = toU16(_ph.getVin(), 1000.0f);
  _snapshot.ph_vout_millivolt = toU16(_ph.getVout(), 1000.0f);
  _snapshot.ph_vn_millivolt = toU16(_ph.getVn(), 1000.0f);
  ++_snapshot.updates;
}

void IarduinoWaterQualitySensor::readTds(int16_t temperature_c10, bool temperature_valid) {
  if (!_snapshot.tds_present) {
    _snapshot.tds_status = sensors::WaterQualityStatus::kDisconnected;
    return;
  }

  if (temperature_valid && temperature_c10 >= 0 && temperature_c10 <= 637) {
    (void)_tds.set_t(static_cast<float>(temperature_c10) / 10.0f);
  }

  const float ec = _tds.getEC();
  uint16_t ppm = 0;
  if (!sensors::calculatePpm500(ec, ppm)) {
    _snapshot.tds_status = sensors::WaterQualityStatus::kOutOfRange;
    ++_snapshot.failures;
    return;
  }

  _snapshot.tds_status = sensors::WaterQualityStatus::kOk;
  _snapshot.tds_ppm = ppm;
  _snapshot.tds_module_ppm = _tds.getTDS();
  _snapshot.tds_ec_milli_mscm = toU32(ec, 1000.0f);
  _snapshot.tds_s_milli_mscm = toU32(_tds.get_S(), 1000.0f);
  _snapshot.tds_ro_ohm = _tds.getRo();
  _snapshot.tds_vout_millivolt = toU16(_tds.getVout(), 1000.0f);
  _snapshot.tds_temperature_c10 =
      temperature_valid ? temperature_c10 : static_cast<int16_t>(_tds.get_T() * 10.0f);
  _snapshot.tds_version = _tds.getVersion();
  _snapshot.tds_known_ppm[0] = _tds.getKnownTDS(1);
  _snapshot.tds_known_ppm[1] = _tds.getKnownTDS(2);
  _snapshot.tds_frequency_hz = _tds.getFrequency();
  _snapshot.tds_kp_centi = toU16(_tds.getKp(), 100.0f);
  ++_snapshot.updates;
}

void IarduinoWaterQualitySensor::updateCalibration() {
  if (_snapshot.ph_present) {
    _snapshot.ph_calibration.stage = _ph.getCalibration();
    _snapshot.ph_calibration.active = _snapshot.ph_calibration.stage != 0;
    if (_ph_calibration_active && !_snapshot.ph_calibration.active) {
      _snapshot.ph_calibration.result_known = true;
      _snapshot.ph_calibration.result_ok = _ph.getResultCalib();
    }
    _ph_calibration_active = _snapshot.ph_calibration.active;
  }

  if (_snapshot.tds_present) {
    uint8_t info = 0;
    const uint8_t stage = _tds.getCalibration(&info);
    _snapshot.tds_calibration.stage = stage;
    _snapshot.tds_calibration.info = info;
    _snapshot.tds_calibration.active = stage == 1 || stage == 2;
    if (_tds_calibration_active && !_snapshot.tds_calibration.active) {
      _snapshot.tds_calibration.result_known = true;
      _snapshot.tds_calibration.result_ok = stage != 3;
    }
    if (stage == 3) {
      _snapshot.tds_calibration.result_known = true;
      _snapshot.tds_calibration.result_ok = false;
    }
    _tds_calibration_active = _snapshot.tds_calibration.active;
  }
}

bool IarduinoWaterQualitySensor::startCalibration(sensors::WaterQualityChannel channel,
                                                  uint8_t stage, uint16_t value) {
  if (stage < 1 || stage > 2) {
    return false;
  }

  bool accepted = false;
  if (channel == sensors::WaterQualityChannel::kPh) {
    if (value > 14000u) {
      return false;
    }
    accepted = _ph.setCalibration(stage, static_cast<float>(value) / 1000.0f);
    if (accepted) {
      _snapshot.ph_calibration.result_known = false;
      _snapshot.ph_calibration.result_ok = false;
      _ph_calibration_active = true;
    }
  } else {
    accepted = _tds.setCalibration(stage, value);
    if (accepted) {
      _snapshot.tds_calibration.result_known = false;
      _snapshot.tds_calibration.result_ok = false;
      _tds_calibration_active = true;
    }
  }
  return accepted;
}

}  // namespace io
}  // namespace hydro