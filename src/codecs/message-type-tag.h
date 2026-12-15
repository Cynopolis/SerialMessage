/**
 * @file message-type-tag.h
 * @brief Compile-time type tags identifying decoded message types.
 *
 * Each instantiation of MessageTypeTag<M> has its own storage address, so
 * two distinct message types can never compare equal. Tags let the
 * type-erased dispatch channel verify a handler's expected type at runtime
 * without RTTI: a handler only ever receives a message whose tag matches
 * the one it was registered with.
 */
#pragma once

/**
 * @brief A unique sentinel identifying one message type.
 * @tparam MessageType the message type this tag identifies
 */
template <typename MessageType>
class MessageTypeTag
{
public:
  /**
   * @brief The sentinel address identifying this message type
   * @return a unique per-instantiation pointer
   */
  static constexpr const void *Value() { return static_cast<const void *>(&Marker); }

private:
  /**
  * @brief Storage giving every instantiation a distinct address.
  */
  static constexpr int Marker{0};
};