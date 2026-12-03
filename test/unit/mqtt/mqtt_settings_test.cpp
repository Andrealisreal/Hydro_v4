#include "hydro/mqtt/mqtt_settings.hpp"

#include <cstring>

#include "hydro/mqtt/mqtt_manager.hpp"
#include "test_framework.h"

namespace {

using hydro::io::SettingsStore;
using hydro::io::StoreReadStatus;
using hydro::mqtt::ApplyStatus;
using hydro::mqtt::FieldId;
using hydro::mqtt::kDefaults;
using hydro::mqtt::MqttSettings;
using hydro::mqtt::MqttSettingsManager;
using hydro::mqtt::validate;
using hydro::mqtt::ValidationResult;

class FakeStore final : public SettingsStore {
public:
  StoreReadStatus read(uint8_t* out, size_t capacity, size_t& length) override {
    length = 0;
    if (!_has_data) {
      return StoreReadStatus::kNotFound;
    }
    if (out == nullptr || _length > capacity) {
      return StoreReadStatus::kError;
    }
    std::memcpy(out, _data, _length);
    length = _length;
    return StoreReadStatus::kOk;
  }

  bool write(const uint8_t* data, size_t length) override {
    if (_fail_write || data == nullptr || length > sizeof(_data)) {
      return false;
    }
    std::memcpy(_data, data, length);
    _length = length;
    _has_data = true;
    ++write_count;
    return true;
  }

  bool erase() override {
    _has_data = false;
    _length = 0;
    return true;
  }

  bool _has_data = false;
  bool _fail_write = false;
  uint32_t write_count = 0;

private:
  uint8_t _data[384] = {};
  size_t _length = 0;
};

MqttSettings enabledSettings() {
  MqttSettings settings = kDefaults;
  settings.enabled = true;
  std::strcpy(settings.host, "m6.wqtt.ru");
  std::strcpy(settings.username, "user");
  std::strcpy(settings.password, "secret");
  std::strcpy(settings.device_id, "hydro-01");
  std::strcpy(settings.root_topic, "hydro");
  return settings;
}

}  // namespace

HYDRO_TEST(MqttSettingsValidation, Defaults_disabled_areValid) {
  HYDRO_CHECK(validate(kDefaults).ok());
}

HYDRO_TEST(MqttSettingsValidation, Enabled_withoutHost_isRejected) {
  MqttSettings settings = enabledSettings();
  settings.host[0] = '\0';
  const ValidationResult result = validate(settings);
  HYDRO_CHECK_EQ(static_cast<int>(result.field), static_cast<int>(FieldId::kHost));
}

HYDRO_TEST(MqttSettingsValidation, Host_withUnsupportedCharacter_isRejected) {
  MqttSettings settings = enabledSettings();
  std::strcpy(settings.host, "mqtt.example/test");
  HYDRO_CHECK_EQ(static_cast<int>(validate(settings).field), static_cast<int>(FieldId::kHost));
}

HYDRO_TEST(MqttSettingsValidation, ZeroPort_isRejected) {
  MqttSettings settings = enabledSettings();
  settings.port = 0;
  HYDRO_CHECK_EQ(static_cast<int>(validate(settings).field), static_cast<int>(FieldId::kPort));
}

HYDRO_TEST(MqttSettingsValidation, TopicWildcard_isRejected) {
  MqttSettings settings = enabledSettings();
  std::strcpy(settings.root_topic, "hydro/#");
  HYDRO_CHECK_EQ(static_cast<int>(validate(settings).field), static_cast<int>(FieldId::kRootTopic));
}

HYDRO_TEST(MqttSettingsManager, Apply_validSettings_isPersistedAndReloaded) {
  FakeStore store;
  MqttSettingsManager manager(store);
  const MqttSettings settings = enabledSettings();
  HYDRO_CHECK_EQ(static_cast<int>(manager.apply(settings)),
                 static_cast<int>(ApplyStatus::kApplied));
  HYDRO_CHECK_EQ(store.write_count, 1u);

  MqttSettingsManager restored(store);
  HYDRO_CHECK_EQ(static_cast<int>(restored.load()), 0);
  HYDRO_CHECK(restored.current() == settings);
}

HYDRO_TEST(MqttSettingsManager, Apply_sameSettings_doesNotWriteAgain) {
  FakeStore store;
  MqttSettingsManager manager(store);
  const MqttSettings settings = enabledSettings();
  HYDRO_CHECK(manager.apply(settings) == ApplyStatus::kApplied);
  HYDRO_CHECK(manager.apply(settings) == ApplyStatus::kUnchanged);
  HYDRO_CHECK_EQ(store.write_count, 1u);
}

HYDRO_TEST(MqttSettingsManager, Apply_writeFailure_keepsPreviousSettings) {
  FakeStore store;
  MqttSettingsManager manager(store);
  const MqttSettings settings = enabledSettings();
  HYDRO_CHECK(manager.apply(settings) == ApplyStatus::kApplied);
  store._fail_write = true;
  MqttSettings changed = settings;
  changed.port = 1884;
  HYDRO_CHECK(manager.apply(changed) == ApplyStatus::kSaveFailed);
  HYDRO_CHECK(manager.current() == settings);
}

HYDRO_TEST(MqttSettingsManager, CorruptedBlock_fallsBackToDefaults) {
  FakeStore store;
  MqttSettingsManager writer(store);
  HYDRO_CHECK(writer.apply(enabledSettings()) == ApplyStatus::kApplied);
  // The fake store exposes only behavior through its read/write contract; corrupt
  // the persisted bytes by replacing them with a short invalid block.
  store._fail_write = false;
  const uint8_t invalid[] = {0x01, 0x02, 0x03};
  HYDRO_CHECK(store.write(invalid, sizeof(invalid)));

  MqttSettingsManager reader(store);
  HYDRO_CHECK_EQ(static_cast<int>(reader.load()), 3);
  HYDRO_CHECK(reader.current() == kDefaults);
}