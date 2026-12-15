#ifndef BLUETOOTH_BYTE_SOURCE_H_
#define BLUETOOTH_BYTE_SOURCE_H_
#include "bluetooth-byte-source.h"
#endif // BLUETOOTH_BYTE_SOURCE_H_

#include <cstring>

BluetoothByteSource::BluetoothByteSource(BluetoothSerial &bluetoothSerial,
                                         const char *bluetoothName)
    : bluetoothSerial(bluetoothSerial) {
  // Copy so the name outlives the caller's storage; anything longer than
  // NAME_CAPACITY is truncated.
  size_t nameLength = strlen(bluetoothName);
  if (nameLength > NAME_CAPACITY - 1) {
    nameLength = NAME_CAPACITY - 1;
  }
  memcpy(this->bluetoothName.data(), bluetoothName, nameLength);
  this->bluetoothName[nameLength] = '\0';
}

void BluetoothByteSource::Init() {
  bluetoothSerial.begin(bluetoothName.data());
}

bool BluetoothByteSource::available() {
  return bluetoothSerial.available();
}

// Arduino's read() returns int (-1 on empty); the caller only reads after
// available(), so the cast narrows to the actual byte without sign games.
uint8_t BluetoothByteSource::read()
{
  return static_cast<uint8_t>(bluetoothSerial.read());
}
