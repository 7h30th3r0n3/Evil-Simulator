#pragma once
// M5GFX platform glue for the simulator (picked by the "ARDUINO" branch of platforms/common.hpp).
#include "lgfx/v1/misc/DataWrapper.hpp"
#include "lgfx/v1/misc/enum.hpp"
#include "lgfx/utility/result.hpp"
#include <Arduino.h>
#include <FS.h>
#include <SD.h>
#include <malloc.h>
#include <stdio.h>
namespace lgfx { inline namespace v1 {
  __attribute__((unused)) static inline unsigned long millis(void) { return ::millis(); }
  __attribute__((unused)) static inline unsigned long micros(void) { return ::micros(); }
  __attribute__((unused)) static inline void delay(unsigned long ms) { ::delay(ms); }
  __attribute__((unused)) static inline void delayMicroseconds(unsigned int us) { ::delayMicroseconds(us); }
  static inline void* heap_alloc(size_t n) { return malloc(n); }
  static inline void* heap_alloc_psram(size_t n) { return malloc(n); }
  static inline void* heap_alloc_dma(size_t n) { return malloc(n); }
  static inline void heap_free(void* b) { free(b); }
  static inline bool heap_capable_dma(const void*) { return false; }
  static inline void gpio_hi(uint32_t) {} static inline void gpio_lo(uint32_t) {} static inline bool gpio_in(uint32_t) { return false; }
  enum pin_mode_t { output, input, input_pullup, input_pulldown };
  static inline void pinMode(int_fast16_t, pin_mode_t) {} static inline void lgfxPinMode(int_fast16_t, pin_mode_t) {}

  template <> struct DataWrapperT<fs::File> : public DataWrapper {
    DataWrapperT(fs::File* fp = nullptr) : _fp(fp) { need_transaction = false; }
    int read(uint8_t* b, uint32_t n) override { return _fp->read(b, n); }
    void skip(int32_t o) override { _fp->seek(o, SeekCur); } bool seek(uint32_t o) override { return _fp->seek(o, SeekSet); }
    void close() override { if (_fp) _fp->close(); } int32_t tell() override { return _fp->position(); }
   protected: fs::File* _fp;
  };
  template <> struct DataWrapperT<fs::FS> : public DataWrapperT<fs::File> {
    DataWrapperT(fs::FS* fs, fs::File* fp = nullptr) : DataWrapperT<fs::File>(fp), _fs(fs) {} DataWrapperT(fs::FS& fs, fs::File* fp = nullptr) : DataWrapperT<fs::File>(fp), _fs(&fs) {}
    bool open(const char* p) override { _f = _fs->open(p, "r"); _fp = &_f; return (bool)_f; }
   protected: fs::FS* _fs; fs::File _f;
  };
  template <> struct DataWrapperT<fs::SDFS> : public DataWrapperT<fs::FS> {
    DataWrapperT(fs::SDFS* fs, fs::File* fp = nullptr) : DataWrapperT<fs::FS>(fs, fp) {} DataWrapperT(fs::SDFS& fs, fs::File* fp = nullptr) : DataWrapperT<fs::FS>(&fs, fp) {}
  };
  struct FileWrapper : public DataWrapper {
    FileWrapper() { need_transaction = false; } FILE* _fp = nullptr;
    bool open(const char* p) override { return (_fp = fopen(p, "rb")); } int read(uint8_t* b, uint32_t n) override { return fread(b, 1, n, _fp); }
    void skip(int32_t o) override { fseek(_fp, o, SEEK_CUR); } bool seek(uint32_t o) override { return fseek(_fp, o, SEEK_SET) == 0; }
    void close() override { if (_fp) fclose(_fp); _fp = nullptr; } int32_t tell() override { return ftell(_fp); }
  };
} }
