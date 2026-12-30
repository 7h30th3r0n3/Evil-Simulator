#pragma once
// TCP client over the simulated LAN/Internet (src/net.cpp). Nothing leaves the page.
#include "Arduino.h"
#include "Client.h"
#include <memory>
struct SimConn;
class ESPLwIPClient : public Client { public: virtual void setConnectionTimeout(uint32_t) = 0; using Client::connect; virtual int connect(IPAddress, uint16_t, int32_t) = 0; virtual int connect(const char*, uint16_t, int32_t) = 0; };
class NetworkClient : public ESPLwIPClient {
 public:
  NetworkClient* next = nullptr;
  NetworkClient() { _timeout = 3000; } NetworkClient(int) : NetworkClient() {} explicit NetworkClient(std::shared_ptr<SimConn> c) : NetworkClient() { c_ = c; }
  virtual ~NetworkClient() {}
  int connect(IPAddress ip, uint16_t port) override { return connect(ip, port, _timeout); }
  int connect(IPAddress ip, uint16_t port, int32_t to) override;
  int connect(const char* h, uint16_t port) override { return connect(h, port, _timeout); }
  int connect(const char* h, uint16_t port, int32_t to) override;
  size_t write(uint8_t d) override { return write(&d, 1); } size_t write(const uint8_t* b, size_t n) override; size_t write_P(PGM_P b, size_t n) { return write((const uint8_t*)b, n); }
  size_t write(Stream& s); size_t write(Stream& s, size_t len); using Print::write;
  void flush() override {} int available() override; int read() override; int read(uint8_t* b, size_t n) override; int peek() override; void clear();
  size_t readBytes(char* b, size_t n) override; size_t readBytes(uint8_t* b, size_t n) override { return readBytes((char*)b, n); }
  void stop() override; uint8_t connected() override; void setSSE(bool) {} bool isSSE() { return false; }
  operator bool() override { return connected(); } bool operator==(const bool v) { return bool() == v; } bool operator!=(const bool v) { return bool() != v; } bool operator==(const NetworkClient& r) { return c_ == r.c_; } bool operator!=(const NetworkClient& r) { return !(*this == r); }
  virtual int fd() const { return c_ ? 3 : -1; } int setSocketOption(int, char*, size_t) { return 0; } int setSocketOption(int, int, const void*, size_t) { return 0; } int setOption(int, int*) { return 0; } int getOption(int, int*) { return 0; }
  void setConnectionTimeout(uint32_t ms) override { _timeout = ms; } int setNoDelay(bool) { return 0; } bool getNoDelay() { return true; }
  IPAddress remoteIP() const; uint16_t remotePort() const; IPAddress localIP() const; uint16_t localPort() const; IPAddress remoteIP(int) const { return remoteIP(); }
 protected: std::shared_ptr<SimConn> c_; int _timeout; bool tls_ = false;
};
