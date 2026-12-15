/**
 * @file message-callback.h
 * @brief Callback and decoded-result types shared by the payload and
 * dispatch layers.
 */
#pragma once
#include "codecs/message-type-tag.h"

#include <cstdint>
#include <functional>
#include <span>

/**
 * @brief The callback and decoded-result types shared by the payload and
 * dispatch layers.
 */
namespace callbacks
{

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

/**
 * @brief A registered handler for message-style payloads, type-erased.
 *
 * Handlers are built through MakeMessageCallback(), which binds them to a
 * message type; the dispatcher only invokes a handler when the incoming
 * message's type tag matches the one the callback was built with (or when
 * the callback accepts any type).
 */
struct MessageCallback
{
  /**
  * @brief The message ID this handler is registered for.
  */
  int32_t messageID;
  /**
  * @brief The message type tag this handler expects; nullptr matches any.
  */
  const void *messageType;
  /**
  * @brief The function to call when a matching message arrives; receives
  * the message as an opaque pointer.
  */
  std::function<void(const void *)> handler;
};

/**
 * @brief Build a message callback safely bound to one message type.
 *
 * The returned callback carries the type's tag, so a handler can never be
 * invoked with a message of a different type: the dispatcher skips
 * non-matching registrations instead of casting.
 * @tparam MessageType the message type the handler expects
 * @param messageId the message ID recorded for diagnostics
 * @param handler the typed handler for this message type
 * @return the type-tagged callback, ready for registration
 */
template <typename MessageType>
MessageCallback MakeMessageCallback(int32_t messageId,
                                    std::function<void(const MessageType &)> handler)
{
  return {messageId, MessageTypeTag<MessageType>::Value(),
          [handler](const void *message) {
            handler(*static_cast<const MessageType *>(message));
          }};
}

} // namespace callbacks
