/**
 * @file bluetooth-byte-source.h
 * @brief ByteSource adapter over a BluetoothSerial transport.
 */
#pragma once

#include <BluetoothSerial.h>

#include "byte-source.h"

class BluetoothByteSource : public ByteSource {
public:
  /**
   * @brief Construct over a BluetoothSerial transport
   * @param bluetoothSerial the transport to read from
   */
  BluetoothByteSource(BluetoothSerial *bluetoothSerial);

  /**
   * @brief Begin the Bluetooth transport
   * @param bluetoothName the name to advertise the connection under
   */
  void Init(const char *bluetoothName);

  /**
   * @brief Check whether bytes are pending on the Bluetooth link
   * @return true if at least one byte can be read
   */
  bool available() override;

  /**
   * @brief Read the next byte from the Bluetooth link
   * @return the next byte; only valid after available() returned true
   */
  char read() override;

private:
  /** @brief The underlying transport. */
  BluetoothSerial *bluetoothSerial;
};

#ifndef BLUETOOTH_BYTE_SOURCE_H_
#define BLUETOOTH_BYTE_SOURCE_H_
#include "bluetooth-byte-source.cpp"
#endif // BLUETOOTH_BYTE_SOURCE_H_