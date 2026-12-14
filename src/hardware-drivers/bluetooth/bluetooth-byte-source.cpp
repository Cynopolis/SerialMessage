#ifndef BLUETOOTH_BYTE_SOURCE_H_
#define BLUETOOTH_BYTE_SOURCE_H_
#include "bluetooth-byte-source.h"
#endif // BLUETOOTH_BYTE_SOURCE_H_

/**
 * @brief Construct over a BluetoothSerial transport
 * @param bluetoothSerial the transport to read from
 */
BluetoothByteSource::BluetoothByteSource(BluetoothSerial *bluetoothSerial)
    : bluetoothSerial(bluetoothSerial) {}

/**
 * @brief Begin the Bluetooth transport
 * @param bluetoothName the name to advertise the connection under
 */
void BluetoothByteSource::Init(const char *bluetoothName) {
  bluetoothSerial->begin(bluetoothName);
}

/**
 * @brief Check whether bytes are pending on the Bluetooth link
 * @return true if at least one byte can be read
 */
bool BluetoothByteSource::available() {
  return bluetoothSerial->available();
}

/**
 * @brief Read the next byte from the Bluetooth link
 * @return the next byte; only valid after available() returned true
 */
char BluetoothByteSource::read() { return bluetoothSerial->read(); }