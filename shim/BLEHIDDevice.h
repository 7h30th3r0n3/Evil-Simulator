#pragma once
#include "BLEDevice.h"
#define HID_KEYBOARD 0x03C1
#define HID_MOUSE 0x03C2
class BLEHIDDevice {
 public:
  BLEHIDDevice(BLEServer* s) : svc_(s->createService((uint16_t)0x1812)), bat_(s->createService((uint16_t)0x180f)) {}
  void reportMap(uint8_t*, uint16_t) {} void startServices() {} BLEService* deviceInfo() { return svc_; } BLEService* hidService() { return svc_; } BLEService* batteryService() { return bat_; }
  BLECharacteristic* manufacturer() { return mk(0x2A29); } void manufacturer(String) {} void pnp(uint8_t, uint16_t, uint16_t, uint16_t) {} void hidInfo(uint8_t, uint8_t) {} void setBatteryLevel(uint8_t) {}
  BLECharacteristic* hidControl() { return mk(0x2A4C); } BLECharacteristic* protocolMode() { return mk(0x2A4E); }
  BLECharacteristic* inputReport(uint8_t) { return mk(0x2A4D); } BLECharacteristic* outputReport(uint8_t) { return mk(0x2A4D); } BLECharacteristic* featureReport(uint8_t) { return mk(0x2A4D); } BLECharacteristic* bootInput() { return mk(0x2A22); } BLECharacteristic* bootOutput() { return mk(0x2A32); }
 private: BLECharacteristic* mk(uint16_t u) { return svc_->createCharacteristic(BLEUUID(u), 6); } BLEService *svc_, *bat_;
};
