#ifndef SERIAL_BYTE_SOURCE_H_
#define SERIAL_BYTE_SOURCE_H_
#include "serial-byte-source.h"
#endif // SERIAL_BYTE_SOURCE_H_

/**
 * @brief Construct over a HardwareSerial transport
 * @param hardwareSerial the transport to read from
 * @param baudRate the baud rate Init() will configure
 */
SerialByteSource::SerialByteSource(HardwareSerial &hardwareSerial,
                                   uint32_t baudRate)
    : hardwareSerial(hardwareSerial), baudRate(baudRate) {}

/**
 * @brief Begin the transport at the configured baud rate
 */
void SerialByteSource::Init() {
  hardwareSerial.begin(baudRate);
}

/**
 * @brief Check whether bytes are pending on the serial port
 * @return true if at least one byte can be read
 */
bool SerialByteSource::available() { return hardwareSerial.available(); }

/**
 * @brief Read the next byte from the serial port
 * @return the next byte; only valid after available() returned true
 */
// Arduino's read() returns int (-1 on empty); the caller only reads after
// available(), so the cast narrows to the actual byte without sign games.
uint8_t SerialByteSource::read() { return static_cast<uint8_t>(hardwareSerial.read()); }
