/**
 * @file message.h
 * @brief This file contains the Message base class which is can be inherited to
 * parse serial messages over any type of protocol
 * @version 1.0.0
 * @author Quinn Henthorne. Contact: quinn.henthorne@gmail.com
 */

#pragma once

#include "frame-decoder.h"
#include "message-callback.h"
#include "messageable.h"
#include "text-args-codec.h"
#include <array>
#include <cstdint>

template <uint32_t SERIAL_BUFFER_SIZE, uint32_t MAX_ARGS,
          uint32_t MAX_CALLBACKS>
class Message : public Messageable {
public:
  /**
   * @brief Initialize the Message object
   * @param baudRate the baud rate of the underlying serial connection
   */
  void Init(uint32_t baudRate) override = 0;

  /**
   * @brief Prints the args array to the serial monitor
   */
  void PrintArgs() override = 0;

  /**
   * @brief Update the Message object and parse any data that's available
   */
  void Update() override;

  /**
   * @brief Returns true if there is new data available
   * @return true if there is new data available
   */
  bool IsNewData() override;

  /**
   * @brief Clears the new data flag
   */
  void ClearNewData() override;

  /**
   * @brief Return a pointer to the args array
   * @return a pointer to the args array
   */
  int32_t *GetArgs() override;

  /**
   * @brief Returns the number of args that have been populated for the current
   * message
   * @return the number of args that have been populated for the current message
   */
  uint32_t GetMaxArgs() override;

  /**
   * @brief Returns the number of args that have been populated for the current
   * message
   * @return the number of args that have been populated for the current message
   */
  uint32_t GetPopulatedArgs() override;

  /**
   * @brief Register a callback function to be called when new data is received
   * @param callback the callback to register, with the message ID it handles
   * @return true if the callback was registered, false if the callback table
   * is full
   */
  bool RegisterCallback(const callback_intf::Callback &callback) override;

protected:
  Message() = default;
  ~Message() = default;

  // Owns fixed buffers; neither copyable nor movable.
  Message(const Message &) = delete;
  Message &operator=(const Message &) = delete;
  Message(Message &&) = delete;
  Message &operator=(Message &&) = delete;

  /**
   * @brief Reads one character from the underlying byte source
   * @return the next character in the serial buffer
   */
  virtual char getChar() = 0;

  /**
   * @brief Checks whether the byte source has data pending
   * @return the number of bytes available in the serial buffer
   */
  virtual uint32_t dataAvailable() = 0;

  /**
   * @brief Call a registered callback function with the received data
   */
  void callCallback();

  /** @brief Framing state machine turning the byte stream into frames. */
  FrameDecoder<SERIAL_BUFFER_SIZE> frameDecoder;

  /** @brief Payload decoder turning frames into int32 arguments. */
  TextArgsCodec<MAX_ARGS, SERIAL_BUFFER_SIZE> argsCodec;

  /** @brief True once a frame has been parsed and not yet consumed. */
  bool newData{false};

  // Re-exported for drivers that use the markers directly (e.g. Telnet's
  // endMarker-as-sentinel); the framing layer owns the definitions.
  /** @brief Re-export of the frame start marker. */
  const char startMarker = framing::START_MARKER;
  /** @brief Re-export of the frame end marker. */
  const char endMarker = framing::END_MARKER;

  /** @brief Table of callbacks to be called when new data is received. */
  std::array<callback_intf::Callback, MAX_CALLBACKS> callbacks;

  /** @brief Number of currently registered callbacks. */
  uint32_t numRegisteredCallbacks{0};
};

#ifndef MESSAGE_H_
#define MESSAGE_H_
#include "message.cpp"
#endif
