#pragma once
#include "NetworkClient.h"
#include "Server.h"
#include <deque>
class NetworkServer : public Server {
 public:
  NetworkServer(uint16_t port = 80, uint8_t = 4) : port_(port) {} NetworkServer(const IPAddress&, uint16_t port = 80, uint8_t = 4) : port_(port) {} ~NetworkServer() { end(); }
  NetworkServer(const NetworkServer& o) : port_(o.port_) {}
  NetworkClient available(); NetworkClient accept() { return available(); } void begin(uint16_t port); void begin() override { begin(0); } void setNoDelay(bool) {} bool getNoDelay() { return true; } bool hasClient() { return !q_.empty(); }
  size_t write(const uint8_t*, size_t) override { return 0; } size_t write(uint8_t) override { return 0; } using Print::write;
  void end(); void close() { end(); } void stop() { end(); } operator bool() { return on_; } int setTimeout(uint32_t) { return 0; } void stopAll() {} uint16_t port() const { return port_; }
  void simAccept(std::shared_ptr<SimConn> c) { q_.push_back(c); }
 private: uint16_t port_; bool on_ = false; std::deque<std::shared_ptr<SimConn>> q_;
};
