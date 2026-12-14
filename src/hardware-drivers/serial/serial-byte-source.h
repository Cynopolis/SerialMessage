/**
 * @file serial-byte-source.h
 * @brief ByteSource adapter over a HardwareSerial transport.
 */
#pragma once

#include <Arduino.h>
#include <cstdint>

#include "byte-source.h"

class SerialByteSource : public ByteSource {
public:
  /**
   * @brief Construct over a HardwareSerial transport
   * @param hardwareSerial the transport to read from
   */
  SerialByteSource(HardwareSerial *hardwareSerial);

  /**
   * @brief Begin the transport
   * @param baudRate the baud rate to configure
   */
  void Init(uint32_t baudRate);

  /**
   * @brief Check whether bytes are pending on the serial port
   * @return true if at least one byte can be read
   */
  bool available() override;

  /**
   * @brief Read the next byte from the serial port
   * @return the next byte; only valid after available() returned true
   */
  char read() override;

private:
  /** @brief The underlying transport. */
  HardwareSerial *hardwareSerial;
};

#ifndef SERIAL_BYTE_SOURCE_H_
#define SERIAL_BYTE_SOURCE_H_
#include "serial-byte-source.cpp"
#endif // SERIAL_BYTE_SOURCE_H_