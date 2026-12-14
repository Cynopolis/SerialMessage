#ifndef MESSAGE_H_
#define MESSAGE_H_
#include "message.h"
#endif

#include <cstdlib>
#include <cstring>

/**
 * @brief Update the Message object and parse any data that's available
 */
template <uint32_t SERIAL_BUFFER_SIZE, uint32_t MAX_ARGS,
          uint32_t MAX_CALLBACKS>
void Message<SERIAL_BUFFER_SIZE, MAX_ARGS, MAX_CALLBACKS>::Update() {
  // Pump the byte source into the frame decoder until a frame completes or
  // the source drains. Bytes after a completed frame stay in the source for
  // the next Update().
  if (!this->frameDecoder.FrameReady()) {
    while (this->dataAvailable() > 0) {
      this->frameDecoder.ProcessByte(this->getChar());
      if (this->frameDecoder.FrameReady()) {
        break;
      }
    }
  }
  if (this->frameDecoder.FrameReady()) {
    DecodeStatus status = this->argsCodec.Decode(
        this->frameDecoder.FrameData(), this->frameDecoder.FrameLength());
    this->frameDecoder.ClearFrame();
    if (status == DecodeStatus::OK) {
      // TOO_MANY_ARGS frames are dropped: no new-data flag, no dispatch.
      // (The original code wrote out of bounds here; see the refactor plan.)
      this->newData = true;
      callCallback();
    }
  }
}

/**
 * @brief Returns true if there is new data available
 * @return true if there is new data available
 */
template <uint32_t SERIAL_BUFFER_SIZE, uint32_t MAX_ARGS,
          uint32_t MAX_CALLBACKS>
bool Message<SERIAL_BUFFER_SIZE, MAX_ARGS, MAX_CALLBACKS>::IsNewData() {
  return this->newData;
}

/**
 * @brief Clears the new data flag
 */
template <uint32_t SERIAL_BUFFER_SIZE, uint32_t MAX_ARGS,
          uint32_t MAX_CALLBACKS>
void Message<SERIAL_BUFFER_SIZE, MAX_ARGS, MAX_CALLBACKS>::ClearNewData() {
  this->newData = false;
}

/**
 * @brief Return a pointer to the args array
 * @return a pointer to the args array
 */
template <uint32_t SERIAL_BUFFER_SIZE, uint32_t MAX_ARGS,
          uint32_t MAX_CALLBACKS>
int32_t *Message<SERIAL_BUFFER_SIZE, MAX_ARGS, MAX_CALLBACKS>::GetArgs() {
  return argsCodec.Args();
}

/**
 * @brief Returns the number of args that have been populated for the current
 * message
 * @return the number of args that have been populated for the current message
 */
template <uint32_t SERIAL_BUFFER_SIZE, uint32_t MAX_ARGS,
          uint32_t MAX_CALLBACKS>
uint32_t Message<SERIAL_BUFFER_SIZE, MAX_ARGS, MAX_CALLBACKS>::GetMaxArgs() {
  return MAX_ARGS;
}

/**
 * @brief Returns the number of args that have been populated for the current
 * message
 * @return the number of args that have been populated for the current message
 */
template <uint32_t SERIAL_BUFFER_SIZE, uint32_t MAX_ARGS,
          uint32_t MAX_CALLBACKS>
uint32_t
Message<SERIAL_BUFFER_SIZE, MAX_ARGS, MAX_CALLBACKS>::GetPopulatedArgs() {
  return argsCodec.Count();
}

/**
 * @brief Register a callback function to be called when new data is received
 * @param callback the callback to register, with the message ID it handles
 * @return true if the callback was registered, false if the callback table
 * is full
 */
template <uint32_t SERIAL_BUFFER_SIZE, uint32_t MAX_ARGS,
          uint32_t MAX_CALLBACKS>
bool Message<SERIAL_BUFFER_SIZE, MAX_ARGS, MAX_CALLBACKS>::RegisterCallback(
    const callback_intf::Callback &callback) {
  if (numRegisteredCallbacks < MAX_CALLBACKS) {
    callbacks[numRegisteredCallbacks] = callback;
    numRegisteredCallbacks++;
    return true;
  } else {
    return false;
  }
}

/**
 * @brief Call a registered callback function with the received data
 */
template <uint32_t SERIAL_BUFFER_SIZE, uint32_t MAX_ARGS,
          uint32_t MAX_CALLBACKS>
void Message<SERIAL_BUFFER_SIZE, MAX_ARGS, MAX_CALLBACKS>::callCallback() {
  for (uint32_t i = 0; i < numRegisteredCallbacks; i++) {
    if (callbacks[i].messageID ==
        argsCodec.MessageId()) { // the first arg is the message ID
      bool dataProcessed = callbacks[i].function(
          reinterpret_cast<uint32_t *>(argsCodec.Args()), argsCodec.Count());
      if (dataProcessed) {
        // If the callback function returns true, we can clear the new data flag
        this->ClearNewData();
      }
    }
  }
}