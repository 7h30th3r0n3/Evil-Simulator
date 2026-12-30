#pragma once
// Just enough NTLMv2 to play both ends: fictional clients that log on to the firmware's
// capture servers, and fictional servers that check the logins the firmware sends.
#include <string>
std::string md4(const std::string& d);
std::string hmacMd5(const std::string& k, const std::string& d);
std::string utf16(const std::string& s);
std::string le(uint64_t v, int n);
uint64_t rdLe(const std::string& s, size_t p, int n);
std::string b64(const std::string& d); std::string unb64(const std::string& s);
std::string ntlmType1();
std::string ntlmType2(const std::string& challenge, const std::string& host, const std::string& domain);
std::string ntlmType3(const std::string& type2, const std::string& user, const std::string& domain, const std::string& host, const std::string& pass);
struct NtlmLogin { std::string user, domain; bool anonymous = false, ok = false; };
bool ntlmParse3(const std::string& t3, NtlmLogin& l, std::string& nt);
bool ntlmCheck(const std::string& t3, const std::string& challenge, const std::string& pass);
