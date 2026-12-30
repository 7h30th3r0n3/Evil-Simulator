#pragma once
// SX1262 stand-in: RX packets come from the fake LoRa mesh in src/world.cpp.
#include "Arduino.h"
#include "SPI.h"
#include <vector>
#define RADIOLIB_ERR_NONE 0
#define RADIOLIB_ERR_CRC_MISMATCH -7
#define RADIOLIB_ERR_RX_TIMEOUT -6
#define RADIOLIB_SX126X_SYNC_WORD_PRIVATE 0x12
#define RADIOLIB_SX126X_SYNC_WORD_PUBLIC 0x34
#define RADIOLIB_NC 0xFFFFFFFF
class Module { public: Module(uint32_t, uint32_t, uint32_t, uint32_t, SPIClass&) {} Module(uint32_t, uint32_t, uint32_t, uint32_t = 0) {} Module(uint32_t, uint32_t, uint32_t, uint32_t, SPIClass&, SPISettings) {} };
class SX1262 {
 public:
  SX1262(Module*); ~SX1262(); int16_t begin(float f = 434, float bw = 125, uint8_t sf = 9, uint8_t cr = 7, uint8_t sw = 0x12, int8_t p = 10, uint16_t pre = 8, float tcxo = 1.6, bool ldo = false) { freq = f; this->bw = bw; this->sf = sf; sync = sw; return 0; }
  int16_t standby() { rx = false; return 0; } int16_t sleep(bool = true) { return 0; } int16_t startReceive() { rx = true; return 0; } int16_t startReceive(uint32_t) { rx = true; return 0; } int16_t transmit(uint8_t* d, size_t n, uint8_t = 0); int16_t startTransmit(uint8_t* d, size_t n, uint8_t = 0) { return transmit(d, n); } int16_t finishTransmit() { return 0; }
  size_t getPacketLength(bool = true) { return pkt.size(); } int16_t readData(uint8_t* b, size_t n) { memcpy(b, pkt.data(), n < pkt.size() ? n : pkt.size()); return 0; } float getRSSI(bool = true) { return rssi; } float getSNR() { return snr; } float getFrequencyError(bool = false) { return 120; }
  int16_t setFrequency(float f) { freq = f; return 0; } int16_t setBandwidth(float b) { bw = b; return 0; } int16_t setSpreadingFactor(uint8_t s) { sf = s; return 0; } int16_t setCodingRate(uint8_t) { return 0; } int16_t setSyncWord(uint8_t s, uint8_t = 0x44) { sync = s; return 0; } int16_t setOutputPower(int8_t) { return 0; } int16_t setPreambleLength(size_t) { return 0; } int16_t setCurrentLimit(float) { return 0; } int16_t setCRC(uint8_t, uint16_t = 0, uint16_t = 0, bool = true) { return 0; } int16_t setDio2AsRfSwitch(bool = true) { return 0; } int16_t invertIQ(bool) { return 0; } int16_t explicitHeader() { return 0; } int16_t setRxBoostedGainMode(bool, bool = true) { return 0; } int16_t setTCXO(float, uint32_t = 5000) { return 0; }
  void setDio1Action(void (*f)(void)) { isr = f; } void clearDio1Action() { isr = nullptr; } void setPacketReceivedAction(void (*f)(void)) { isr = f; } uint32_t getTimeOnAir(size_t n) { return 1000 * (n * 2 + 50); }
  void simRx(const std::vector<uint8_t>& p, float r, float s) { pkt = p; rssi = r; snr = s; if (isr) isr(); }
  bool rx = false; float freq = 868, bw = 125, rssi = 0, snr = 0; uint8_t sf = 7, sync = 0x34; std::vector<uint8_t> pkt; void (*isr)(void) = nullptr;
};
