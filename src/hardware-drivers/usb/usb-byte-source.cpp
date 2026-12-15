#ifndef USB_BYTE_SOURCE_H_
#define USB_BYTE_SOURCE_H_
#include "usb-byte-source.h"
#endif // USB_BYTE_SOURCE_H_

/**
 * @brief Construct over a USBCDC transport
 * @param usbSerial the transport to read from
 */
UsbByteSource::UsbByteSource(USBCDC &usbSerial) : usbSerial(usbSerial) {}

/**
 * @brief Begin the USB CDC transport (no baud rate: USB has none)
 */
void UsbByteSource::Init() { usbSerial.begin(); }

/**
 * @brief Check whether bytes are pending on the USB link
 * @return true if at least one byte can be read
 */
bool UsbByteSource::available() { return usbSerial.available(); }

/**
 * @brief Read the next byte from the USB link
 * @return the next byte; only valid after available() returned true
 */
// Arduino's read() returns int (-1 on empty); the caller only reads after
// available(), so the cast narrows to the actual byte without sign games.
uint8_t UsbByteSource::read() { return static_cast<uint8_t>(usbSerial.read()); }