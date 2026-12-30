#pragma once
#include "FS.h"
#include "SPI.h"
#include <vector>
typedef enum { CARD_NONE, CARD_MMC, CARD_SD, CARD_SDHC, CARD_UNKNOWN } sdcard_type_t;
namespace fs {
class SDFS : public FS {
 public:
  SDFS(); bool begin(uint8_t cs = 5, SPIClass& = SPI, uint32_t = 4000000, const char* = "/sd", uint8_t = 5, bool = false); void end() {} sdcard_type_t cardType() { return CARD_SDHC; }
  uint64_t cardSize() { return 15931539456ULL; } size_t numSectors() { return 31116288; } size_t sectorSize() { return on_ ? 512 : 0; } uint64_t totalBytes() { return 15923150848ULL; } uint64_t usedBytes() { return 48234496ULL; }
  bool readRAW(uint8_t* b, uint32_t) { memset(b, 0, 512); return true; } bool writeRAW(uint8_t*, uint32_t) { return true; }
 private: bool on_ = false;
};
}
extern fs::SDFS SD;
using namespace fs; typedef fs::File SDFile; typedef fs::SDFS SDFileSystemClass;
