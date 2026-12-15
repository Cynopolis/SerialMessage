/**
 * @file usb-byte-source.h
 * @brief ByteSource adapter over a USBCDC (USB serial) transport.
 */
#pragma once

#include <USBCDC.h>

#include "byte-source.h"

class UsbByteSource : public ByteSource {
public:
  /**
   * @brief Construct over a USBCDC transport
   * @param usbSerial the transport to read from
   */
  UsbByteSource(USBCDC &usbSerial);

  /**
   * @brief Begin the USB CDC transport (no baud rate: USB has none)
   */
  void Init();

  /**
   * @brief Check whether bytes are pending on the USB link
   * @return true if at least one byte can be read
   */
  bool available() override;

  /**
   * @brief Read the next byte from the USB link
   * @return the next byte; only valid after available() returned true
   */
  uint8_t read() override;

private:
  /**
  * @brief The underlying transport.
  */
  USBCDC &usbSerial;
};

#ifndef USB_BYTE_SOURCE_H_
#define USB_BYTE_SOURCE_H_
#include "usb-byte-source.cpp"
#endif // USB_BYTE_SOURCE_H_