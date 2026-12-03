#include "hydro/web/wifi_form.hpp"

#include <cstring>

namespace hydro {
namespace web {
namespace {

enum class Field : uint8_t {
  kSsid0,
  kPassword0,
  kSsid1,
  kPassword1,
  kSsid2,
  kPassword2,
  kSsid3,
  kPassword3,
  kApPassword,
  kApPasswordConfirm,
  kCount,
};

struct FieldName {
  const char* name;
  Field field;
};

constexpr FieldName kNames[] = {
    {"ssid0", Field::kSsid0},
    {"password0", Field::kPassword0},
    {"ssid1", Field::kSsid1},
    {"password1", Field::kPassword1},
    {"ssid2", Field::kSsid2},
    {"password2", Field::kPassword2},
    {"ssid3", Field::kSsid3},
    {"password3", Field::kPassword3},
    {"ap_password", Field::kApPassword},
    {"ap_password_confirm", Field::kApPasswordConfirm},
};

constexpr uint8_t kFieldCount = static_cast<uint8_t>(Field::kCount);

int fieldIndex(const char* key, size_t key_length) noexcept {
  for (uint8_t index = 0; index < kFieldCount; ++index) {
    if (std::strlen(kNames[index].name) == key_length &&
        std::memcmp(kNames[index].name, key, key_length) == 0) {
      return index;
    }
  }
  return -1;
}

bool setField(WifiSettingsForm& form, Field field, const char* value, size_t length) noexcept {
  char* target = nullptr;
  size_t capacity = 0;
  switch (field) {
    case Field::kSsid0:
    case Field::kSsid1:
    case Field::kSsid2:
    case Field::kSsid3: {
      const uint8_t index = static_cast<uint8_t>(field) / 2U;
      target = form.ssids[index];
      capacity = sizeof(form.ssids[index]);
      break;
    }
    case Field::kPassword0:
    case Field::kPassword1:
    case Field::kPassword2:
    case Field::kPassword3: {
      const uint8_t index = static_cast<uint8_t>(field) / 2U;
      target = form.passwords[index];
      capacity = sizeof(form.passwords[index]);
      break;
    }
    case Field::kApPassword:
      target = form.ap_password;
      capacity = sizeof(form.ap_password);
      break;
    case Field::kApPasswordConfirm:
      target = form.ap_password_confirm;
      capacity = sizeof(form.ap_password_confirm);
      break;
    case Field::kCount:
      return false;
  }
  if (length >= capacity) {
    return false;
  }
  std::memcpy(target, value, length);
  target[length] = '\0';
  return true;
}

}  // namespace

bool parseWifiForm(const char* body, size_t length, WifiSettingsForm& out,
                   const char*& failed_message) noexcept {
  failed_message = nullptr;
  if (body == nullptr || length == 0) {
    failed_message = "Форма сети пуста.";
    return false;
  }
  WifiSettingsForm parsed{};
  bool seen[kFieldCount] = {};
  size_t position = 0;
  while (position < length) {
    size_t end = position;
    while (end < length && body[end] != '\n' && body[end] != '&' && body[end] != '\r') {
      ++end;
    }
    if (end > position) {
      size_t separator = position;
      while (separator < end && body[separator] != '=') {
        ++separator;
      }
      if (separator == end) {
        failed_message = "Поле Wi-Fi должно иметь вид имя=значение.";
        return false;
      }
      const int index = fieldIndex(body + position, separator - position);
      if (index < 0) {
        failed_message = "Форма содержит неизвестное поле.";
        return false;
      }
      if (seen[index]) {
        failed_message = "Форма содержит повторяющееся поле.";
        return false;
      }
      seen[index] = true;
      if (!setField(parsed, kNames[index].field, body + separator + 1U, end - separator - 1U)) {
        failed_message = "Значение поля слишком длинное.";
        return false;
      }
    }
    position = end + 1U;
  }
  for (uint8_t index = 0; index < kFieldCount; ++index) {
    if (!seen[index]) {
      failed_message = "Форма Wi-Fi неполная. Обновите страницу и повторите.";
      return false;
    }
  }
  out = parsed;
  return true;
}

bool applyWifiForm(const WifiSettingsForm& form, const net::WifiSettings& current,
                   net::WifiSettings& out, net::WifiValidationError& error) noexcept {
  net::WifiSettings candidate{};
  net::setWifiDefaults(candidate);
  if (form.ap_password[0] == '\0' && form.ap_password_confirm[0] == '\0') {
    std::memcpy(candidate.ap_password, current.ap_password, sizeof(candidate.ap_password));
  } else {
    if (std::strcmp(form.ap_password, form.ap_password_confirm) != 0) {
      error = net::WifiValidationError::kApPassword;
      return false;
    }
    if (!net::copyWifiText(candidate.ap_password, sizeof(candidate.ap_password),
                           form.ap_password)) {
      error = net::WifiValidationError::kApPassword;
      return false;
    }
  }

  for (uint8_t form_index = 0; form_index < net::kWifiMaxProfiles; ++form_index) {
    if (form.ssids[form_index][0] == '\0') {
      if (form.passwords[form_index][0] != '\0') {
        error = net::WifiValidationError::kSsid;
        return false;
      }
      continue;
    }
    if (candidate.profile_count >= net::kWifiMaxProfiles) {
      error = net::WifiValidationError::kProfileCount;
      return false;
    }
    net::WifiProfile& profile = candidate.profiles[candidate.profile_count];
    if (!net::copyWifiText(profile.ssid, sizeof(profile.ssid), form.ssids[form_index])) {
      error = net::WifiValidationError::kSsid;
      return false;
    }
    if (form.passwords[form_index][0] != '\0') {
      if (!net::copyWifiText(profile.password, sizeof(profile.password),
                             form.passwords[form_index])) {
        error = net::WifiValidationError::kPassword;
        return false;
      }
    } else {
      bool retained = false;
      for (uint8_t previous = 0; previous < current.profile_count; ++previous) {
        if (std::strcmp(current.profiles[previous].ssid, profile.ssid) == 0) {
          std::memcpy(profile.password, current.profiles[previous].password,
                      sizeof(profile.password));
          retained = true;
          break;
        }
      }
      if (!retained) {
        // Пустой пароль для нового SSID означает открытую сеть. Для уже
        // сохранённого SSID пустое поле выше трактуется как «сохранить пароль».
      }
    }
    ++candidate.profile_count;
  }

  if (candidate.profile_count == 0) {
    error = net::WifiValidationError::kProfileCount;
    return false;
  }
  if (current.ap_password[0] == '\0' ||
      std::strcmp(current.ap_password, net::kDefaultWifiApPassword) == 0) {
    if (form.ap_password[0] == '\0') {
      error = net::WifiValidationError::kApPassword;
      return false;
    }
  }
  candidate.schema_version = current.schema_version;
  if (!net::validateWifiSettings(candidate, error)) {
    return false;
  }
  out = candidate;
  return true;
}

const char* wifiValidationMessage(net::WifiValidationError error) noexcept {
  switch (error) {
    case net::WifiValidationError::kNone:
      return "Сетевые настройки корректны.";
    case net::WifiValidationError::kSchemaVersion:
      return "Неизвестная версия настроек сети.";
    case net::WifiValidationError::kProfileCount:
      return "Нужно указать от одной до четырёх Wi-Fi-сетей.";
    case net::WifiValidationError::kSsid:
      return "SSID обязателен, не длиннее 32 символов и без управляющих символов.";
    case net::WifiValidationError::kPassword:
      return "Пароль новой Wi-Fi-сети должен содержать 8…63 символа.";
    case net::WifiValidationError::kDuplicateSsid:
      return "SSID Wi-Fi-сетей должны быть разными.";
    case net::WifiValidationError::kApPassword:
      return "Новый пароль доступа должен быть длиной 8…63 символа, а подтверждение должно "
             "совпадать.";
  }
  return "Сетевые настройки некорректны.";
}

}  // namespace web
}  // namespace hydro