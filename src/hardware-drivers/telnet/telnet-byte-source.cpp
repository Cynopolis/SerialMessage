#ifndef TELNET_BYTE_SOURCE_H_
#define TELNET_BYTE_SOURCE_H_
#include "telnet-byte-source.h"
#endif // TELNET_BYTE_SOURCE_H_

/**
 * @brief Construct over an ESPTelnet transport
 * @param telnet the transport to read from
 */
TelnetByteSource::TelnetByteSource(ESPTelnet *telnet) : telnet(telnet) {}

/**
 * @brief Begin the telnet transport and register the input callback
 * @param callback invoked with each chunk of received input
 */
void TelnetByteSource::Init(void (*callback)(std::string data)) {
  telnet->begin(23);
  telnet->onInputReceived(callback);
}

/**
 * @brief Stage received text as the next bytes to read
 * @param data the NUL-terminated text to stage
 */
void TelnetByteSource::SetString(const char *data) {
  incomingDataLength = strlen(data);
  incomingDataCharIndex = 0;
  incomingData = data;
}

/**
 * @brief Check whether staged text remains
 * @return true if at least one staged byte can be read
 */
bool TelnetByteSource::available() {
  return incomingData != nullptr && incomingDataCharIndex < incomingDataLength;
}

/**
 * @brief Read the next staged byte
 * @return the next byte; only valid after available() returned true
 */
char TelnetByteSource::read() {
  if (!available()) {
    // The pump gates every read on available(); returning 0 keeps a stray
    // read harmless instead of smuggling in a framing character.
    return '\0';
  }
  return incomingData[incomingDataCharIndex++];
}