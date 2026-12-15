#ifndef BLUETOOTH_BYTE_SOURCE_H_
#define BLUETOOTH_BYTE_SOURCE_H_
#include "bluetooth-byte-source.h"
#endif // BLUETOOTH_BYTE_SOURCE_H_

#include <cstring>

/**
 * @brief Construct over a BluetoothSerial transport
 * @param bluetoothSerial the transport to read from
 * @param bluetoothName the name to advertise the connection under
 */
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

/**
 * @brief Begin the Bluetooth transport under the copied name
 */
void BluetoothByteSource::Init() {
  bluetoothSerial.begin(bluetoothName.data());
}

/**
 * @brief Check whether bytes are pending on the Bluetooth link
 * @return true if at least one byte can be read
 */
bool BluetoothByteSource::available() {
  return bluetoothSerial.available();
}

/**
 * @brief Read the next byte from the Bluetooth link
 * @return the next byte; only valid after available() returned true
 */
// Arduino's read() returns int (-1 on empty); the caller only reads after
// available(), so the cast narrows to the actual byte without sign games.
uint8_t BluetoothByteSource::read()
{
  return static_cast<uint8_t>(bluetoothSerial.read());
}
