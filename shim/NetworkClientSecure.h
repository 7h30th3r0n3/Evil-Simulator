#pragma once
#include "NetworkClient.h"
class NetworkClientSecure : public NetworkClient {
 public:
  NetworkClientSecure() { tls_ = true; } NetworkClientSecure(int) { tls_ = true; } using NetworkClient::connect;
  int connect(IPAddress ip, uint16_t p, const char*, const char*, const char*) { return NetworkClient::connect(ip, p); } int connect(const char* h, uint16_t p, const char*, const char*, const char*) { return NetworkClient::connect(h, p); }
  int connect(IPAddress ip, uint16_t p, const char*, const char*, const char*, const char*) { return NetworkClient::connect(ip, p); }
  int connect(const char* h, uint16_t p, const char*, const char*) { return NetworkClient::connect(h, p); }
  int lastError(char* b, size_t n) { if (n) b[0] = 0; return 0; } void setInsecure() {} void setPreSharedKey(const char*, const char*) {} void setCACert(const char*) {} void setCertificate(const char*) {} void setPrivateKey(const char*) {} void setCACertBundle(const uint8_t*, size_t) {}
  bool verify(const char*, const char*) { return true; } void setHandshakeTimeout(unsigned long) {} void setAlpnProtocols(const char**) {} void setPlainStart() {} int startTLS() { return 1; }
};
