#pragma once

#include <atomic>
#include <cstddef>
#include <cstdint>

#include "hydro/update/update_session.hpp"

namespace hydro {
namespace update {

/// @brief Максимальный размер одного HTTP image chunk.
constexpr size_t kUpdateChunkSize = 4096;

enum class UpdateCommandType : uint8_t {
  kOpen = 0,
  kWrite,
  kStatus,
  kCommit,
  kCancel,
};

/// @brief Команда из HTTP-задачи в основной цикл управления.
struct UpdateCommand {
  uint32_t sequence;
  UpdateCommandType type;
  uint32_t now_ms;
  char pin[kPinLength + 1];
  char manifest_json[kCanonicalManifestLength];
  char signature_base64[kManifestSignatureLength];
  char session_id[kSessionTokenLength];
  /// @brief Borrowed HTTP upload buffer; valid until the waiting submit returns.
  ///
  /// The WebServer upload callback submits one command and waits synchronously
  /// for the control loop to consume it before returning to WebServer. Keeping
  /// the pointer instead of copying 4096 bytes into every mailbox object avoids
  /// three large DRAM copies while preserving the task boundary.
  const uint8_t* chunk;
  uint16_t chunk_length;
};

/// @brief Результат обработки одной update-команды.
struct UpdateResult {
  uint32_t sequence;
  bool accepted;
  SessionOpenStatus open_status;
  ImageWriteStatus write_status;
  CommitStatus commit_status;
  SessionInfo session;
  UpdateStatus status;
};

/// @brief Однослойная очередь update-команд с результатами по sequence.
///
/// @details HTTP-задача только копирует bounded request metadata в mailbox.
/// Для image write поле `chunk` является заимствованным указателем: HTTP-задача
/// не возвращается из multipart callback, пока основной loop не обработает
/// команду. OTA writer, PIN и safety читаются и вызываются из основного loop().
class UpdateMailbox {
public:
  /// @brief Положить команду; вторая параллельная команда получает отказ.
  [[nodiscard]] bool submit(const UpdateCommand& command, uint32_t& sequence) noexcept;

  /// @brief Забрать команду из основного цикла.
  [[nodiscard]] bool take(UpdateCommand& command) noexcept;

  /// @brief Опубликовать результат исполнения.
  void publishResult(const UpdateResult& result) noexcept;

  /// @brief Забрать результат своей команды.
  [[nodiscard]] bool takeResult(uint32_t sequence, UpdateResult& result) noexcept;

private:
  void lock() const noexcept;
  void unlock() const noexcept;

  mutable std::atomic<bool> _busy{false};
  bool _has_command = false;
  UpdateCommand _command{};
  uint32_t _next_sequence = 1;
  bool _has_result = false;
  UpdateResult _result{};
};

}  // namespace update
}  // namespace hydro