#include "hydro/update/update_mailbox.hpp"

#include <cstring>

#include "test_framework.h"

HYDRO_TEST(UpdateMailbox, submitTakeCopiesBoundedCommand) {
  hydro::update::UpdateMailbox mailbox;
  hydro::update::UpdateCommand command{};
  uint8_t chunk[] = {1, 2, 3};
  uint32_t sequence = 0;
  command.now_ms = 42;
  command.chunk_length = 3;
  command.chunk = chunk;

  HYDRO_CHECK(mailbox.submit(command, sequence));
  HYDRO_CHECK(sequence != 0);
  HYDRO_CHECK(!mailbox.submit(command, sequence));
  hydro::update::UpdateCommand taken{};
  HYDRO_CHECK(mailbox.take(taken));
  HYDRO_CHECK_EQ(taken.now_ms, 42);
  HYDRO_CHECK_EQ(taken.chunk_length, 3);
  HYDRO_CHECK(taken.chunk == chunk);
  HYDRO_CHECK_EQ(taken.chunk[2], 3);
  HYDRO_CHECK(!mailbox.take(taken));
}

HYDRO_TEST(UpdateMailbox, submitTakeCopiesMaximumImageChunk) {
  hydro::update::UpdateMailbox mailbox;
  hydro::update::UpdateCommand command{};
  uint8_t chunk[hydro::update::kUpdateChunkSize] = {};
  uint32_t sequence = 0;
  command.type = hydro::update::UpdateCommandType::kWrite;
  command.chunk_length = static_cast<uint16_t>(hydro::update::kUpdateChunkSize);
  for (size_t index = 0; index < hydro::update::kUpdateChunkSize; ++index) {
    chunk[index] = static_cast<uint8_t>(index ^ 0xA5U);
  }
  command.chunk = chunk;

  HYDRO_CHECK(mailbox.submit(command, sequence));
  hydro::update::UpdateCommand taken{};
  HYDRO_CHECK(mailbox.take(taken));
  HYDRO_CHECK_EQ(taken.chunk_length, hydro::update::kUpdateChunkSize);
  HYDRO_CHECK(taken.chunk == chunk);
  HYDRO_CHECK_EQ(taken.chunk[0], 0xA5U);
  HYDRO_CHECK_EQ(taken.chunk[2048], static_cast<uint8_t>(2048U ^ 0xA5U));
  HYDRO_CHECK_EQ(taken.chunk[4095], static_cast<uint8_t>(4095U ^ 0xA5U));
}

HYDRO_TEST(UpdateMailbox, commandDoesNotEmbedImageChunk) {
  // A command carries the lifetime-bounded HTTP pointer, not a second 4096-byte
  // array. This prevents the upload path from silently regaining large copies.
  HYDRO_CHECK(sizeof(hydro::update::UpdateCommand) < 2048U);
}

HYDRO_TEST(UpdateMailbox, resultIsMatchedBySequence) {
  hydro::update::UpdateMailbox mailbox;
  hydro::update::UpdateCommand command{};
  uint32_t sequence = 0;
  HYDRO_CHECK(mailbox.submit(command, sequence));
  HYDRO_CHECK(mailbox.take(command));

  hydro::update::UpdateResult result{};
  result.sequence = sequence;
  result.accepted = true;
  mailbox.publishResult(result);

  hydro::update::UpdateResult taken{};
  HYDRO_CHECK(!mailbox.takeResult(sequence + 1U, taken));
  HYDRO_CHECK(mailbox.takeResult(sequence, taken));
  HYDRO_CHECK(taken.accepted);
  HYDRO_CHECK(!mailbox.takeResult(sequence, taken));
}