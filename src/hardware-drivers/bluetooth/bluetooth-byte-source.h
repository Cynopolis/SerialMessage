/**
 * @file bluetooth-byte-source.h
 * @brief ByteSource adapter over a BluetoothSerial transport.
 */
#pragma once

#include <BluetoothSerial.h>
#include <array>
#include <cstdint>

#include "byte-source.h"

class BluetoothByteSource : public ByteSource {
public:
  /** @brief Storage for the advertised name; names longer than this are
   * truncated (classic Bluetooth names are 32 bytes or shorter in practice). */
  static constexpr uint32_t NAME_CAPACITY = 32;

  /**
   * @brief Construct over a BluetoothSerial transport
   * @param bluetoothSerial the transport to read from
   * @param bluetoothName the name to advertise the connection under; copied
   * into the source, so the caller's storage need not outlive the call
   */
  BluetoothByteSource(BluetoothSerial &bluetoothSerial, const char *bluetoothName);

  /**
   * @brief Begin the Bluetooth transport under the copied name
   */
  void Init();

  /**
   * @brief Check whether bytes are pending on the Bluetooth link
   * @return true if at least one byte can be read
   */
  bool available() override;

  /**
   * @brief Read the next byte from the Bluetooth link
   * @return the next byte; only valid after available() returned true
   */
  uint8_t read() override;

private:
  /**
  * @brief The underlying transport.
  */
  BluetoothSerial &bluetoothSerial;
  /**
  * @brief Copy of the name to advertise the connection under, NUL-terminated.
  */
  std::array<char, NAME_CAPACITY> bluetoothName{{}};
};

#ifndef BLUETOOTH_BYTE_SOURCE_H_
#define BLUETOOTH_BYTE_SOURCE_H_
#include "bluetooth-byte-source.cpp"
#endif // BLUETOOTH_BYTE_SOURCE_H_