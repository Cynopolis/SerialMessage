#ifndef TELNET_BYTE_SOURCE_H_
#define TELNET_BYTE_SOURCE_H_
#include "telnet-byte-source.h"
#endif // TELNET_BYTE_SOURCE_H_

/**
 * @brief Construct over an ESPTelnet transport
 * @param telnet the transport to read from
 */
template <uint32_t STAGE_CAPACITY>
TelnetByteSource<STAGE_CAPACITY>::TelnetByteSource(ESPTelnet *telnet)
    : telnet(telnet) {}

/**
 * @brief Begin the telnet transport and register the input callback
 * @param callback invoked with each chunk of received input
 */
template <uint32_t STAGE_CAPACITY>
void TelnetByteSource<STAGE_CAPACITY>::Init(void (*callback)(std::string data)) {
  telnet->begin(23);
  telnet->onInputReceived(callback);
}

/**
 * @brief Stage received text as the next bytes to read
 * @param data the NUL-terminated text to stage
 */
template <uint32_t STAGE_CAPACITY>
void TelnetByteSource<STAGE_CAPACITY>::SetString(const char *data) {
  // Copy so the staged bytes outlive the caller's storage: ESPTelnet passes
  // its input std::string by value, which is destroyed when the callback
  // returns, long before the pump reads it.
  stagedLength = static_cast<uint32_t>(strlen(data));
  if (stagedLength > STAGE_CAPACITY) {
    stagedLength = STAGE_CAPACITY;
  }
  memcpy(stagedData, data, stagedLength);
  stagedIndex = 0;
}

/**
 * @brief Check whether staged text remains
 * @return true if at least one staged byte can be read
 */
template <uint32_t STAGE_CAPACITY>
bool TelnetByteSource<STAGE_CAPACITY>::available() {
  return stagedIndex < stagedLength;
}

/**
 * @brief Read the next staged byte
 * @return the next byte; only valid after available() returned true
 */
template <uint32_t STAGE_CAPACITY>
char TelnetByteSource<STAGE_CAPACITY>::read() {
  if (!available()) {
    // The pump gates every read on available(); returning 0 keeps a stray
    // read harmless instead of smuggling in a framing character.
    return '\0';
  }
  return stagedData[stagedIndex++];
}