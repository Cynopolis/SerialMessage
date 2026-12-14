/**
 * @file messageable.h
 * @brief Type-erased interface for Message objects.
 *
 * Messageable lets consumers hold pointers/references to message objects
 * without knowing (or specifying) the template parameters of the concrete
 * Message<SERIAL_BUFFER_SIZE, MAX_ARGS, MAX_CALLBACKS> class. The templated
 * Message class implements this interface; code that only needs to call the
 * common message API can depend on Messageable instead.
 */

#pragma once

#include "message-callback.h"
#include <cstdint>

class Messageable {
public:
  Messageable() = default;
  virtual ~Messageable() = default;

  // Interfaces are referenced through pointers; not copyable or movable.
  Messageable(const Messageable &) = delete;
  Messageable &operator=(const Messageable &) = delete;
  Messageable(Messageable &&) = delete;
  Messageable &operator=(Messageable &&) = delete;

  /**
   * @brief Initialize the Message object
   * @param baudRate the baud rate of the underlying serial connection
   */
  virtual void Init(uint32_t baudRate) = 0;

  /**
   * @brief Prints the args array to the serial monitor
   */
  virtual void PrintArgs() = 0;

  /**
   * @brief Update the Message object and parse any data that's available
   */
  virtual void Update() = 0;

  /**
   * @brief Returns true if there is new data available
   * @return true if there is new data available
   */
  virtual bool IsNewData() = 0;

  /**
   * @brief Clears the new data flag
   */
  virtual void ClearNewData() = 0;

  /**
   * @brief Return a pointer to the args array
   * @return a pointer to the args array
   */
  virtual int32_t *GetArgs() = 0;

  /**
   * @brief Returns the number of args that have been populated for the current
   * message
   * @return the number of args that have been populated for the current message
   */
  virtual uint32_t GetMaxArgs() = 0;

  /**
   * @brief Returns the number of args that have been populated for the current
   * message
   * @return the number of args that have been populated for the current message
   */
  virtual uint32_t GetPopulatedArgs() = 0;

  /**
   * @brief Register a callback function to be called when new data is received
   * @param callback the callback to register, with the message ID it handles
   * @return true if the callback was registered, false if the callback table
   * is full
   */
  virtual bool RegisterCallback(const callback_intf::Callback &callback) = 0;
};