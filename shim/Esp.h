#pragma once
#include <stdint.h>
#include "WString.h"
class EspClass {
 public:
  void restart(); uint32_t getHeapSize() { return 327680; }
  uint32_t getFreeHeap(); uint32_t getMinFreeHeap(); uint32_t getMaxAllocHeap();
  uint32_t getPsramSize() { return 0; } uint32_t getFreePsram() { return 0; } uint32_t getMinFreePsram() { return 0; } uint32_t getMaxAllocPsram() { return 0; }
  const char* getChipModel() { return "ESP32-S3"; } uint8_t getChipRevision() { return 2; } uint8_t getChipCores() { return 2; }
  uint32_t getCpuFreqMHz(); uint32_t getCycleCount(); const char* getSdkVersion() { return "v5.5.4"; } const char* getCoreVersion() { return "3.3.10"; }
  uint32_t getFlashChipSize() { return 8388608; } uint32_t getFlashChipSpeed() { return 80000000; }
  uint32_t getSketchSize() { return 3900000; } uint32_t getFreeSketchSpace() { return 200000; } String getSketchMD5() { return "simulator"; }
  uint64_t getEfuseMac();
};
extern EspClass ESP;
