#pragma once
#include "Arduino.h"
#define SPI_MODE0 0
#define SPI_MODE1 1
#define SPI_MODE2 2
#define SPI_MODE3 3
#define FSPI 0
#define HSPI 1
#define VSPI 2
#define SPI_MSBFIRST 1
#define SPI_LSBFIRST 0
struct SPISettings { SPISettings(uint32_t c = 1000000, uint8_t o = 1, uint8_t m = 0) : _clock(c), _bitOrder(o), _dataMode(m) {} uint32_t _clock; uint8_t _bitOrder, _dataMode; };
class SPIClass {
 public:
  SPIClass(uint8_t b = FSPI) : bus_(b) {} bool begin(int8_t sck = -1, int8_t miso = -1, int8_t mosi = -1, int8_t ss = -1) { return true; } void end() {} void setHwCs(bool) {} void setFrequency(uint32_t) {} void setDataMode(uint8_t) {} void setBitOrder(uint8_t) {} void setClockDivider(uint32_t) {}
  void beginTransaction(SPISettings) {} void endTransaction() {} uint8_t transfer(uint8_t d); uint16_t transfer16(uint16_t d) { uint8_t h = transfer(d >> 8); return (h << 8) | transfer(d); } void transfer(void* b, uint32_t n) { auto* p = (uint8_t*)b; while (n--) { *p = transfer(*p); p++; } }
  void transferBytes(const uint8_t* o, uint8_t* i, uint32_t n) { while (n--) { uint8_t r = transfer(o ? *o++ : 0xFF); if (i) *i++ = r; } } void write(uint8_t d) { transfer(d); } void writeBytes(const uint8_t* d, uint32_t n) { while (n--) transfer(*d++); } int8_t pinSS() { return -1; }
 private: uint8_t bus_;
};
extern SPIClass SPI;
