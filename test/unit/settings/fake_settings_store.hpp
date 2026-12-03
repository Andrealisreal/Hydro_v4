#pragma once

#include <cstddef>
#include <cstdint>
#include <cstring>

#include "hydro/io/settings_store.hpp"

namespace hydro {
namespace test {

/// @brief Подставное хранилище настроек для host-тестов.
///
/// @details Позволяет воспроизвести отсутствие данных, ошибку чтения и ошибку
/// записи, а также посчитать число обращений — это нужно, чтобы проверить
/// «запись только при фактическом изменении» (план §3.8.4).
class FakeSettingsStore final : public io::SettingsStore {
public:
  /// @brief Размер внутреннего буфера.
  static constexpr size_t kCapacity = 128;

  io::StoreReadStatus read(uint8_t* out, size_t capacity, size_t& out_length) override {
    ++read_count;
    out_length = 0;
    if (fail_read) {
      return io::StoreReadStatus::kError;
    }
    if (!has_data) {
      return io::StoreReadStatus::kNotFound;
    }
    if (length > capacity) {
      return io::StoreReadStatus::kError;
    }
    std::memcpy(out, data, length);
    out_length = length;
    return io::StoreReadStatus::kOk;
  }

  bool write(const uint8_t* in, size_t in_length) override {
    ++write_count;
    if (fail_write || in == nullptr || in_length == 0 || in_length > kCapacity) {
      return false;
    }
    std::memcpy(data, in, in_length);
    length = in_length;
    has_data = true;
    return true;
  }

  bool erase() override {
    has_data = false;
    length = 0;
    return true;
  }

  /// @brief Положить готовый блок, как будто он сохранён ранее.
  void setBlob(const uint8_t* in, size_t in_length) {
    std::memcpy(data, in, in_length);
    length = in_length;
    has_data = true;
  }

  bool has_data = false;         ///< Блок присутствует.
  size_t length = 0;             ///< Длина блока.
  uint8_t data[kCapacity] = {};  ///< Содержимое блока.
  bool fail_read = false;        ///< Имитация отказа чтения.
  bool fail_write = false;       ///< Имитация отказа записи.
  int read_count = 0;            ///< Число обращений на чтение.
  int write_count = 0;           ///< Число обращений на запись.
};

}  // namespace test
}  // namespace hydro