#ifndef MESSAGE_H_
#define MESSAGE_H_
#include "message.h"
#endif

#include <cstdlib>
#include <cstring>

template <uint32_t SERIAL_BUFFER_SIZE, uint32_t MAX_ARGS,
          uint32_t MAX_CALLBACKS>
void Message<SERIAL_BUFFER_SIZE, MAX_ARGS,
             MAX_CALLBACKS>::parseData() { // split the data into its parts
  this->populatedArgs = 0;                 // reset the populated args counter
  char *indx; // this is used by strtok() as an index
  int i = 0;
  indx = strtok(temp_data, ","); // get the first part - the string
  while (indx != nullptr) {
    this->args[i] = atoi(indx);
    populatedArgs++;
    i++;
    indx =
        strtok(nullptr, ","); // this continues where the previous call left off
  }
}

template <uint32_t SERIAL_BUFFER_SIZE, uint32_t MAX_ARGS,
          uint32_t MAX_CALLBACKS>
void Message<SERIAL_BUFFER_SIZE, MAX_ARGS, MAX_CALLBACKS>::Update() {
  // Pump the byte source into the frame decoder until a frame completes or
  // the source drains. Bytes after a completed frame stay in the source for
  // the next Update().
  if (!this->frameDecoder.frameReady()) {
    while (this->dataAvailable() > 0) {
      this->frameDecoder.processByte(this->getChar());
      if (this->frameDecoder.frameReady()) {
        break;
      }
    }
  }
  if (this->frameDecoder.frameReady()) {
    strcpy(temp_data, this->frameDecoder.frameData());
    // this temporary copy is necessary to protect the original data
    //   because strtok() used in parseData() replaces the commas with \0
    parseData();
    this->newData = true;
    this->frameDecoder.clearFrame();
    callCallback();
  }
}

template <uint32_t SERIAL_BUFFER_SIZE, uint32_t MAX_ARGS,
          uint32_t MAX_CALLBACKS>
bool Message<SERIAL_BUFFER_SIZE, MAX_ARGS, MAX_CALLBACKS>::IsNewData() {
  return this->newData;
}

template <uint32_t SERIAL_BUFFER_SIZE, uint32_t MAX_ARGS,
          uint32_t MAX_CALLBACKS>
void Message<SERIAL_BUFFER_SIZE, MAX_ARGS, MAX_CALLBACKS>::ClearNewData() {
  this->newData = false;
}

template <uint32_t SERIAL_BUFFER_SIZE, uint32_t MAX_ARGS,
          uint32_t MAX_CALLBACKS>
int32_t *Message<SERIAL_BUFFER_SIZE, MAX_ARGS, MAX_CALLBACKS>::GetArgs() {
  return args.data();
}

template <uint32_t SERIAL_BUFFER_SIZE, uint32_t MAX_ARGS,
          uint32_t MAX_CALLBACKS>
uint32_t Message<SERIAL_BUFFER_SIZE, MAX_ARGS, MAX_CALLBACKS>::GetMaxArgs() {
  return MAX_ARGS;
}

template <uint32_t SERIAL_BUFFER_SIZE, uint32_t MAX_ARGS,
          uint32_t MAX_CALLBACKS>
uint32_t
Message<SERIAL_BUFFER_SIZE, MAX_ARGS, MAX_CALLBACKS>::GetPopulatedArgs() {
  return populatedArgs;
}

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

template <uint32_t SERIAL_BUFFER_SIZE, uint32_t MAX_ARGS,
          uint32_t MAX_CALLBACKS>
void Message<SERIAL_BUFFER_SIZE, MAX_ARGS, MAX_CALLBACKS>::callCallback() {
  for (uint32_t i = 0; i < numRegisteredCallbacks; i++) {
    if (callbacks[i].messageID ==
        this->args[0]) { // the first arg is the message ID
      bool dataProcessed =
          callbacks[i].function(reinterpret_cast<uint32_t *>(this->args.data()),
                                this->GetPopulatedArgs());
      if (dataProcessed) {
        // If the callback function returns true, we can clear the new data flag
        this->ClearNewData();
      }
    }
  }
}