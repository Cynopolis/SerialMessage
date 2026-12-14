/**
 * @file message-callback.h
 * @brief Callback and decoded-result types shared by the payload and
 * dispatch layers.
 */
#pragma once
#include <cstdint>
#include <functional>

/**
 * @brief The decoded result of a payload: a view over the int32 argument
 * array produced by the most recent successful decode.
 *
 * The view is only valid until the next Update() that decodes a frame;
 * copy or consume the values before then.
 */
struct ArgsResult {
  /** @brief Pointer to the decoded arguments (valid up to count). */
  const int32_t *args;
  /** @brief Number of decoded arguments. */
  uint32_t count;
  /** @brief Message ID convention: the first decoded argument (0 if none). */
  int32_t messageId;
};

namespace callback_intf {
/**
 * @brief A registered handler: a message ID plus the function to call when
 * a frame decodes to that ID.
 *
 * Handlers are std::function so consumers can capture state; note that the
 * project bans the heap, so keep captures small (libstdc++ stores captures
 * up to its small-buffer threshold inline, larger captures allocate).
 */
struct Callback {
  /** @brief The message ID this handler is registered for. */
  int32_t messageID;
  /** @brief The function to call when this message is received. */
  std::function<void(const ArgsResult &)> handler;
};
} // namespace callback_intf