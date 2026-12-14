/**
 * @file telnet-byte-source.h
 * @brief ByteSource adapter over an ESPTelnet transport.
 *
 * ESPTelnet delivers input through a C callback taking std::string, so the
 * consumer wires that callback to SetString(); the parser then pumps the
 * staged text through this ByteSource like any other transport.
 */
#pragma once

#include <ESPTelnet.h>
#include <cstdint>
#include <cstring>
#include <string>

#include "byte-source.h"

class TelnetByteSource : public ByteSource {
public:
  /**
   * @brief Construct over an ESPTelnet transport
   * @param telnet the transport to read from
   */
  TelnetByteSource(ESPTelnet *telnet);

  /**
   * @brief Begin the telnet transport and register the input callback
   * @param callback invoked with each chunk of received input; wire it to
   * SetString() to stage the text for parsing
   * @pre The WiFi object must have a state of WL_CONNECTED
   */
  void Init(void (*callback)(std::string data));

  /**
   * @brief Stage received text as the next bytes to read
   *
   * Unlike the old TelnetMessage::SetString this does not parse anything
   * itself: parsing belongs to the facade's Update() pump, which reads the
   * staged text through available()/read().
   *
   * @param data the NUL-terminated text to stage; must outlive the staging
   */
  void SetString(const char *data);

  /**
   * @brief Check whether staged text remains
   * @return true if at least one staged byte can be read
   */
  bool available() override;

  /**
   * @brief Read the next staged byte
   * @return the next byte; only valid after available() returned true
   */
  char read() override;

private:
  /** @brief The underlying transport. */
  ESPTelnet *telnet;
  /** @brief The staged text, or nullptr when nothing is staged. */
  const char *incomingData{nullptr};
  /** @brief Length of the staged text. */
  uint32_t incomingDataLength{0};
  /** @brief Read position within the staged text. */
  uint32_t incomingDataCharIndex{0};
};

#ifndef TELNET_BYTE_SOURCE_H_
#define TELNET_BYTE_SOURCE_H_
#include "telnet-byte-source.cpp"
#endif // TELNET_BYTE_SOURCE_H_