/**
 * @file callback-dispatcher.h
 * @brief Dispatch layer: fixed-size registration tables that call the
 * right handlers when a decoded frame arrives.
 *
 * It knows nothing about framing or
 * decoding — it receives an already-decoded payload and routes it. The
 * argument channel matches handlers by message ID; the message channel
 * matches by message type tag. MessageParser only knows the
 * Dispatcher interface, never a concrete table size.
 */
#pragma once

#include "callbacks/message-callback.h"

#include <array>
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

/**
 * @brief Routes decoded results to handlers by message ID (arguments) and
 * by message type tag (messages).
 * @tparam MAX_CALLBACKS capacity of the argument registration table.
 * @tparam MAX_MESSAGE_CALLBACKS capacity of the message registration table.
 */
template <uint32_t MAX_CALLBACKS, uint32_t MAX_MESSAGE_CALLBACKS = 0>
class CallbackDispatcher : public Dispatcher
{
public:
  CallbackDispatcher() = default;
  ~CallbackDispatcher() override = default;

  // Owns a fixed table; neither copyable nor movable.
  CallbackDispatcher(const CallbackDispatcher &) = delete;
  CallbackDispatcher &operator=(const CallbackDispatcher &) = delete;
  CallbackDispatcher(CallbackDispatcher &&) = delete;
  CallbackDispatcher &operator=(CallbackDispatcher &&) = delete;

  /**
   * @brief Register a handler for a message ID
   * @param callback the callback to register, with the message ID it handles
   * @return true if the callback was registered, false if the table is full
   */
  bool Register(const callbacks::Callback &callback) override
  {
    if (numRegisteredCallbacks >= MAX_CALLBACKS)
    {
      return false;
    }
    callbacks[numRegisteredCallbacks] = callback;
    numRegisteredCallbacks++;
    return true;
  }

  /**
   * @brief Invoke every handler registered for the message ID
   * @param result the decoded payload to dispatch
   * @param messageID the message ID the payload decodes to
   */
  void Dispatch(const callbacks::ArgsResult &result, int32_t messageID) override
  {
    for (uint32_t i = 0; i < numRegisteredCallbacks; i++)
    {
      if (callbacks[i].messageID == messageID)
      {
        // A default-constructed callbacks::Callback has no handler; calling an empty
        // std::function would throw, so skip it rather than crash the pump.
        if (callbacks[i].handler)
        {
          callbacks[i].handler(result);
        }
      }
    }
  }

  /**
   * @brief Count the registered argument handlers
   * @return the number of currently registered callbacks
   */
  uint32_t Count() const { return numRegisteredCallbacks; }

  /**
   * @brief Register a handler for message-style payloads
   * @param callback the callback to register, built by callbacks::MakeMessageCallback
   * @return true if the callback was registered, false if the table is full
   */
  bool RegisterMessageCallback(const callbacks::MessageCallback &callback) override
  {
    if (numRegisteredMessageCallbacks >= MAX_MESSAGE_CALLBACKS)
    {
      return false;
    }
    messageCallbacks[numRegisteredMessageCallbacks] = callback;
    numRegisteredMessageCallbacks++;
    return true;
  }

  /**
   * @brief Invoke every handler registered for the message's type
   * @param message the decoded message, type-erased
   * @param messageType the message's type tag
   */
  void DispatchMessage(const void *message, const void *messageType) override
  {
    for (uint32_t i = 0; i < numRegisteredMessageCallbacks; i++)
    {
      // A nullptr tag accepts any message; otherwise only an exact tag
      // match is invoked, so a handler never receives a message of a type
      // it was not built for.
      if (messageCallbacks[i].messageType == nullptr ||
          messageCallbacks[i].messageType == messageType)
      {
        // A default-constructed callbacks::MessageCallback has no handler; calling an
        // empty std::function would throw, so skip it rather than crash.
        if (messageCallbacks[i].handler)
        {
          messageCallbacks[i].handler(message);
        }
      }
    }
  }

  /**
   * @brief Count the registered message handlers
   * @return the number of currently registered message callbacks
   */
  uint32_t CountMessageCallbacks() const { return numRegisteredMessageCallbacks; }

private:
  /**
  * @brief Table of registered callbacks.
  */
  std::array<callbacks::Callback, MAX_CALLBACKS> callbacks{};
  /**
  * @brief Number currently registered callbacks.
  */
  uint32_t numRegisteredCallbacks{0};
  /**
  * @brief Table of registered message callbacks.
  */
  std::array<callbacks::MessageCallback, MAX_MESSAGE_CALLBACKS> messageCallbacks{};
  /**
  * @brief Number currently registered message callbacks.
  */
  uint32_t numRegisteredMessageCallbacks{0};
};
