/**
 * @file callback-dispatcher.h
 * @brief Dispatch layer: a fixed-size registration table that calls the
 * right handlers when a decoded frame arrives.
 *
 * Extracted from Message::callCallback() (phase 3 of the
 * separation-of-concerns refactor). It knows nothing about framing or
 * decoding — it receives an already-decoded ArgsResult and matches it
 * against registered message IDs.
 */
#pragma once

#include "message-callback.h"

#include <array>
#include <cstdint>

/**
 * @brief Routes decoded results to handlers by message ID.
 * @tparam MAX_CALLBACKS capacity of the registration table.
 */
template <uint32_t MAX_CALLBACKS>
class CallbackDispatcher {
public:
  CallbackDispatcher() = default;
  ~CallbackDispatcher() = default;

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
  bool Register(const callback_intf::Callback &callback) {
    if (numRegisteredCallbacks >= MAX_CALLBACKS) {
      return false;
    }
    callbacks[numRegisteredCallbacks] = callback;
    numRegisteredCallbacks++;
    return true;
  }

  /**
   * @brief Invoke every handler registered for the result's message ID
   * @param result the decoded payload to dispatch
   */
  void Dispatch(const ArgsResult &result) {
    for (uint32_t i = 0; i < numRegisteredCallbacks; i++) {
      if (callbacks[i].messageID == result.messageId) {
        // A default-constructed Callback has no handler; calling an empty
        // std::function would throw, so skip it rather than crash the pump.
        if (callbacks[i].handler) {
          callbacks[i].handler(result);
        }
      }
    }
  }

  /**
   * @brief Count the registered handlers
   * @return the number of currently registered callbacks
   */
  uint32_t Count() const { return numRegisteredCallbacks; }

private:
  /** @brief Table of registered callbacks. */
  std::array<callback_intf::Callback, MAX_CALLBACKS> callbacks{};
  /** @brief Number of currently registered callbacks. */
  uint32_t numRegisteredCallbacks{0};
};