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

/**
 * @brief ByteSource adapter over an ESPTelnet transport.
 * @tparam STAGE_CAPACITY size of the staging buffer; SetString() truncates
 * text longer than this
 */
template <uint32_t STAGE_CAPACITY = 256>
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
   * staged text through available()/read(). The text is copied into the
   * internal staging buffer, so the caller's storage need not outlive the
   * call (ESPTelnet hands its input std::string by value; storing the
   * pointer would dangle the moment the callback returned). Text longer
   * than STAGE_CAPACITY is truncated, and staging replaces any text the
   * pump has not read yet.
   *
   * @param data the NUL-terminated text to stage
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
  /** @brief Snapshot of the received text awaiting the pump. */
  char stagedData[STAGE_CAPACITY];
  /** @brief Number of staged bytes. */
  uint32_t stagedLength{0};
  /** @brief Read position within the staged text. */
  uint32_t stagedIndex{0};
};

#ifndef TELNET_BYTE_SOURCE_H_
#define TELNET_BYTE_SOURCE_H_
#include "telnet-byte-source.cpp"
#endif // TELNET_BYTE_SOURCE_H_