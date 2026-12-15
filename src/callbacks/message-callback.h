/**
 * @file message-callback.h
 * @brief Callback and decoded-result types shared by the payload and
 * dispatch layers.
 */
#pragma once
#include <cstdint>
#include <functional>
#include <span>

/**
 * @brief The decoded result of a payload: a view over the payload codec's
 * argument array produced by the most recent successful decode.
 *
 * The view is only valid until the next Update() that decodes a frame;
 * copy or consume the values before then.
 */
using ArgsResult = std::span<const int32_t>;

/**
 * @brief A registered handler: a message ID plus the function to call when
 * a frame decodes to that ID. The message ID is not part of the dispatch
 * payload — the dispatcher matches it against the frame's ID and hands the
 * handler only the arguments.
 *
 * Handlers are std::function so consumers can capture state; note that the
 * project bans the heap, so keep captures small (libstdc++ stores captures
 * up to its small-buffer threshold inline, larger captures allocate).
 */
struct Callback
{
  /**
  * @brief The message ID this handler is registered for.
  */
  int32_t messageID;
  /**
  * @brief The function to call when this message is received.
  */
  std::function<void(const ArgsResult &)> handler;
};
