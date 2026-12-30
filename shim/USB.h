#pragma once
#include "Arduino.h"
#include "esp_event_base.h"
class ESPUSB { public: bool begin(); operator bool() const { return true; } bool productName(const char*) { return true; } bool manufacturerName(const char*) { return true; } bool serialNumber(const char*) { return true; } bool VID(uint16_t) { return true; } bool PID(uint16_t) { return true; } bool webUSB(bool) { return true; } bool usbClass(uint8_t) { return true; } bool usbSubClass(uint8_t) { return true; } bool usbProtocol(uint8_t) { return true; } void onEvent(esp_event_handler_t) {} };
extern ESPUSB USB;
