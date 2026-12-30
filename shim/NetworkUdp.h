#pragma once
#include "Arduino.h"
#include "Udp.h"
#include <deque>
#include <vector>
class NetworkUDP : public UDP {
 public:
  NetworkUDP() {} ~NetworkUDP() { stop(); }
  uint8_t begin(IPAddress, uint16_t p) { return begin(p); } uint8_t begin(uint16_t p) override; uint8_t beginMulticast(IPAddress a, uint16_t p) { return begin(p); } void stop() override;
  int beginMulticastPacket() { return 1; } int beginPacket() { return 1; } int beginPacket(IPAddress ip, uint16_t port) override; int beginPacket(const char* host, uint16_t port) override; int endPacket() override;
  size_t write(uint8_t c) override { tx_.push_back(c); return 1; } size_t write(const uint8_t* b, size_t n) override { tx_.insert(tx_.end(), b, b + n); return n; } using Print::write;
  int parsePacket() override; int available() override { return cur_.size() - pos_; } int read() override { return pos_ < cur_.size() ? cur_[pos_++] : -1; } int read(unsigned char* b, size_t n) override; int read(char* b, size_t n) override { return read((unsigned char*)b, n); }
  int peek() override { return pos_ < cur_.size() ? cur_[pos_] : -1; } void flush() override {} void clear() { pos_ = cur_.size(); } IPAddress remoteIP() override { return rip_; } uint16_t remotePort() override { return rport_; }
  uint16_t localPort() const { return port_; } void simFeed(IPAddress from, uint16_t port, std::vector<uint8_t> d, uint32_t delayMs = 5);
 private: struct Pkt { IPAddress ip; uint16_t port; std::vector<uint8_t> d; uint32_t at; }; std::deque<Pkt> q_; std::vector<uint8_t> tx_, cur_; size_t pos_ = 0; IPAddress rip_, dip_; uint16_t rport_ = 0, dport_ = 0, port_ = 0; bool on_ = false;
};
