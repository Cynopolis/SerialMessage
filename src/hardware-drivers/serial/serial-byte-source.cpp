#ifndef SERIAL_BYTE_SOURCE_H_
#define SERIAL_BYTE_SOURCE_H_
#include "serial-byte-source.h"
#endif // SERIAL_BYTE_SOURCE_H_

SerialByteSource::SerialByteSource(HardwareSerial &hardwareSerial,
                                   uint32_t baudRate)
    : hardwareSerial(hardwareSerial), baudRate(baudRate) {}

void SerialByteSource::Init() {
  hardwareSerial.begin(baudRate);
}

bool SerialByteSource::available() { return hardwareSerial.available(); }

// Arduino's read() returns int (-1 on empty); the caller only reads after
// available(), so the cast narrows to the actual byte without sign games.
uint8_t SerialByteSource::read() { return static_cast<uint8_t>(hardwareSerial.read()); }
