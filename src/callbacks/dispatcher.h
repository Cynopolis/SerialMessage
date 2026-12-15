/**
 * @file dispatcher.h
 * @brief Dispatch interface: the registration and dispatch surface the
 * parser hands decoded results to.
 *
 * Implementations route already-decoded payloads to handlers — it knows
 * nothing about framing or decoding. The argument channel matches handlers
 * by message ID; the message channel matches by message type tag.
 * MessageParser only knows the Dispatcher interface, never a concrete
 * table size.
 */
#pragma once

#include "callbacks/message-callback.h"

#include <cstdint>

/**
 * @brief Type-erased registration and dispatch surface used by MessageParser.
 */
class Dispatcher
{
public:
  Dispatcher() = default;
  virtual ~Dispatcher() = default;

  // Dispatchers are referenced through references; not copyable or movable.
  Dispatcher(const Dispatcher &) = delete;
  Dispatcher &operator=(const Dispatcher &) = delete;
  Dispatcher(Dispatcher &&) = delete;
  Dispatcher &operator=(Dispatcher &&) = delete;

  /**
   * @brief Register a handler for a message ID
   * @param callback the callback to register, with the message ID it handles
   * @return true if the callback was registered, false if the table is full
   */
  virtual bool Register(const callbacks::Callback &callback) = 0;

  /**
   * @brief Invoke every handler registered for the message ID
   * @param result the decoded payload to dispatch
   * @param messageID the message ID the payload decodes to
   */
  virtual void Dispatch(const callbacks::ArgsResult &result, int32_t messageID) = 0;

  /**
   * @brief Register a handler for message-style payloads
   * @param callback the callback to register, built by callbacks::MakeMessageCallback
   * @return true if the callback was registered, false if the table is full
   */
  virtual bool RegisterMessageCallback(const callbacks::MessageCallback &callback) = 0;

  /**
   * @brief Invoke every handler registered for the message's type
   * @param message the decoded message, type-erased
   * @param messageType the message's type tag
   */
  virtual void DispatchMessage(const void *message, const void *messageType) = 0;
};