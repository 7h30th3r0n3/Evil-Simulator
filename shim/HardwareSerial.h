#pragma once
#include "Stream.h"
#include "Print.h"
#include <deque>
#include <functional>
#define SERIAL_8N1 0x800001c
#define SERIAL_8E1 0x800001e
#define SERIAL_8O1 0x800001f
#define SERIAL_8N2 0x800003c
#define SERIAL_7E1 0x800001a
#define SERIAL_7N1 0x8000018
typedef std::function<void(void)> OnReceiveCb;
// One class for USB-CDC (port 0) and the UARTs. A UART talks to a simulated peer
// (GNSS, ESP32-C5, shell...) chosen by src/peers.cpp from the pins it is opened on.
class HardwareSerial : public Stream {
 public:
  explicit HardwareSerial(int port) : port_(port) {}
  ~HardwareSerial() { end(); }
  static HardwareSerial* simOn(int port);   // the instance that currently drives this UART
  void begin(unsigned long baud = 115200, uint32_t cfg = SERIAL_8N1, int8_t rx = -1, int8_t tx = -1, bool inv = false, unsigned long to = 20000UL, uint8_t thr = 120);
  void end(bool full = true);
  void updateBaudRate(unsigned long b) { baud_ = b; }
  unsigned long baudRate() { return baud_; }
  int available() override;
  int availableForWrite() override { return 256; }
  int peek() override;
  int read() override;
  size_t read(uint8_t* b, size_t n);
  size_t read(char* b, size_t n) { return read((uint8_t*)b, n); }
  size_t readBytes(uint8_t* b, size_t n);
  size_t readBytes(char* b, size_t n) override { return readBytes((uint8_t*)b, n); }
  void flush() override {}
  void flush(bool) {}
  size_t write(uint8_t c) override;
  size_t write(const uint8_t* b, size_t n) override;
  size_t write(const char* s) { return write((const uint8_t*)s, strlen(s)); }
  size_t write(const char* s, size_t n) { return write((const uint8_t*)s, n); }
  size_t write(int n) { return write((uint8_t)n); }
  size_t write(unsigned n) { return write((uint8_t)n); }
  size_t write(long n) { return write((uint8_t)n); }
  size_t write(unsigned long n) { return write((uint8_t)n); }
  using Print::write;
  operator bool() const { return port_ == 0 || open_; }
  size_t setRxBufferSize(size_t n) { return n; }
  size_t setTxBufferSize(size_t n) { return n; }
  void setTxTimeoutMs(uint32_t) {}
  void setDebugOutput(bool) {}
  bool setPins(int8_t rx, int8_t tx, int8_t = -1, int8_t = -1) { rxPin = rx; txPin = tx; return true; }
  void onReceive(OnReceiveCb cb, bool = false) { cb_ = cb; }
  bool setRxFIFOFull(uint8_t) { return true; }
  bool setRxInvert(bool) { return true; }
  bool setTxInvert(bool) { return true; }
  // simulator side
  void simFeed(const uint8_t* d, size_t n);
  void simFeed(const char* s) { simFeed((const uint8_t*)s, strlen(s)); }
  bool simOpen() const { return open_; }
  int8_t rxPin = -1, txPin = -1;
 private:
  int port_; bool open_ = false; unsigned long baud_ = 115200;
  std::deque<uint8_t> rx_; OnReceiveCb cb_;
};
extern HardwareSerial Serial, Serial0, Serial1, Serial2;
