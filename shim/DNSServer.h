#pragma once
#include "Arduino.h"
enum class DNSReplyCode { NoError, FormError, ServerFailure, NonExistentDomain, NotImplemented, Refused };
class DNSServer { public: void processNextRequest() {} void setErrorReplyCode(const DNSReplyCode&) {} void setTTL(uint32_t) {} bool start(uint16_t = 53, const String& = "*", const IPAddress& = IPAddress()) { on = true; return true; } bool start(uint16_t p, const char* d, IPAddress ip) { on = true; return true; } void stop() { on = false; } bool isUp() { return on; } bool on = false; };
