#ifndef USB_BYTE_SOURCE_H_
#define USB_BYTE_SOURCE_H_
#include "usb-byte-source.h"
#endif // USB_BYTE_SOURCE_H_

UsbByteSource::UsbByteSource(USBCDC &usbSerial) : usbSerial(usbSerial) {}

void UsbByteSource::Init() { usbSerial.begin(); }

bool UsbByteSource::available() { return usbSerial.available(); }

// Arduino's read() returns int (-1 on empty); the caller only reads after
// available(), so the cast narrows to the actual byte without sign games.
uint8_t UsbByteSource::read() { return static_cast<uint8_t>(usbSerial.read()); }