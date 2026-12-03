#include "hydro/web/status_store.hpp"

#include <cstring>

namespace hydro {
namespace web {

void StatusStore::lock() const noexcept {
  // Флаг занят на время копирования структуры: ожидание ограничено десятками
  // микросекунд, поэтому спинлок проще мьютекса и не требует FreeRTOS.
  while (_busy.exchange(true, std::memory_order_acquire)) {
  }
}

void StatusStore::unlock() const noexcept {
  _busy.store(false, std::memory_order_release);
}

void StatusStore::publish(const StatusSnapshot& snapshot) noexcept {
  lock();
  std::memcpy(&_data, &snapshot, sizeof(_data));
  unlock();
  _published.fetch_add(1, std::memory_order_relaxed);
}

StatusSnapshot StatusStore::copy() const noexcept {
  StatusSnapshot result{};
  lock();
  std::memcpy(&result, &_data, sizeof(result));
  unlock();
  return result;
}

}  // namespace web
}  // namespace hydro
